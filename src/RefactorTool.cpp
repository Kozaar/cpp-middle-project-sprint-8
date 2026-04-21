#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Rewrite/Core/Rewriter.h"
#include "clang/Tooling/Refactoring.h"
#include "clang/Tooling/Tooling.h"

#include <clang/AST/DeclBase.h>
#include <clang/AST/Type.h>
#include <clang/Basic/AttrKinds.h>
#include <clang/Basic/LangOptions.h>
#include <clang/Basic/TokenKinds.h>
#include <clang/Lex/Lexer.h>
#include <unordered_set>

#include "RefactorTool.h"

using namespace clang;
using namespace clang::ast_matchers;
using namespace clang::tooling;

// Метод run вызывается для каждого совпадения с матчем.
// Мы проверяем тип совпадения по bind-именам и применяем рефакторинг.
void RefactorHandler::run(const MatchFinder::MatchResult &Result) {
    auto &Diag = Result.Context->getDiagnostics();
    auto &SM = *Result.SourceManager;  // Получаем SourceManager для проверки isInMainFile

    if (const auto *Dtor = Result.Nodes.getNodeAs<CXXDestructorDecl>("nonVirtualDtor")) {
        handle_nv_dtor(Dtor, Diag, SM);
    }

    if (const auto *Method = Result.Nodes.getNodeAs<CXXMethodDecl>("missingOverride")) {
        handle_miss_override(Method, Diag, SM);
    }

    if (const auto *LoopVar = Result.Nodes.getNodeAs<VarDecl>("loopVar")) {
        handle_crange_for(LoopVar, Diag, SM);
    }
}

// обработка случая невиртуального деструктора
void RefactorHandler::handle_nv_dtor(const CXXDestructorDecl *Dtor, DiagnosticsEngine &Diag, SourceManager &SM) {
    if (!Dtor || Dtor->isVirtual() || Dtor->isImplicit() || !Dtor->isCanonicalDecl()) {
        return;
    }

    auto loc = Dtor->getLocation();
    if (loc.isInvalid() || !SM.isWrittenInMainFile(loc)) {
        return;
    }

    const auto *parent = Dtor->getParent();
    if (!parent || !parent->hasDefinition()) {
        return;
    }

    if (!virtualDtorLocations.insert(loc.getRawEncoding()).second) {
        return;
    }

    if (Rewrite.InsertTextBefore(loc, "virtual ")) {
        return;
    }

    const unsigned DiagID = Diag.getCustomDiagID(DiagnosticsEngine::Remark, "Объявлен деструктор");
    Diag.Report(Dtor->getLocation(), DiagID);
}

// обработка случая отсутствия override
void RefactorHandler::handle_miss_override(const CXXMethodDecl *Method, DiagnosticsEngine &Diag, SourceManager &SM) {
    if (!Method || Method->isImplicit() || (Method->getKind() == Decl::CXXDestructor) || !Method->isCanonicalDecl()) {
        return;
    }

    auto methodLoc = Method->getNameInfo().getEndLoc();
    if (methodLoc.isInvalid() || !SM.isWrittenInMainFile(methodLoc)) {
        return;
    }

    if (!overrideMethodLocations.insert(methodLoc.getRawEncoding()).second) {
        return;
    }

    auto typeInfo = Method->getTypeSourceInfo();
    if (!typeInfo) {
        return;
    }

    auto typeLoc = typeInfo->getTypeLoc();
    if (typeLoc.isNull()) {
        return;
    }

    auto endLoc = typeLoc.getEndLoc();
    if (endLoc.isInvalid()) {
        return;
    }

    auto insertLoc = Lexer::getLocForEndOfToken(endLoc, 0, SM, LangOptions());

    if (Rewrite.InsertTextAfter(insertLoc, " override")) {
        return;
    }

    const unsigned DiagID = Diag.getCustomDiagID(DiagnosticsEngine::Remark, "Объявлен метод");
    Diag.Report(Method->getLocation(), DiagID);
}

// обработка случая отсутствия & в range-for
void RefactorHandler::handle_crange_for(const VarDecl *LoopVar, DiagnosticsEngine &Diag, SourceManager &SM) {
    if (!LoopVar) {
        return;
    }

    auto loc = LoopVar->getLocation();
    if (loc.isInvalid() || !SM.isWrittenInMainFile(loc)) {
        return;
    }

    auto varType = LoopVar->getType();
    if (!varType.isConstQualified() || varType->isReferenceType() || varType->isPointerType() ||
        varType->isFundamentalType()) {
        return;
    }

    const TypeSourceInfo *typeInfo = LoopVar->getTypeSourceInfo();
    if (!typeInfo) {
        return;
    }

    auto typeLoc = typeInfo->getTypeLoc();
    if (typeLoc.isNull()) {
        return;
    }

    auto endTypeLoc = typeLoc.getEndLoc();
    if (endTypeLoc.isInvalid()) {
        return;
    }

    auto insertLoc = Lexer::getLocForEndOfToken(endTypeLoc, 0, SM, LangOptions());

    Rewrite.InsertTextAfter(insertLoc, "&");

    const unsigned DiagID = Diag.getCustomDiagID(DiagnosticsEngine::Remark, "Объявлена переменная");
    Diag.Report(LoopVar->getLocation(), DiagID);
}

// todo: ниже необходимо реализовать матчеры для поиска узлов AST
// note: синтаксис написания матчеров точно такой же как и для использования clang-query
/*
    Пример того, как может выглядеть реализация:
    auto AllClassesMatcher()
    {
        return cxxRecordDecl().bind("classDecl");
    }
*/
auto NvDtorMatcher() {
    // ищем базовый класс у наследника и проверяем виртуальный ли у него деструктор
    return cxxRecordDecl(isDefinition(),
                         hasDirectBase(cxxBaseSpecifier(hasType(cxxRecordDecl(has(
                             cxxDestructorDecl(unless(isVirtual()), unless(isImplicit())).bind("nonVirtualDtor")))))));
}

auto NoOverrideMatcher() {
    return cxxMethodDecl(isOverride(), unless(isImplicit()), unless(hasAttr(clang::attr::Override)))
        .bind("missingOverride");
}

auto NoRefConstVarInRangeLoopMatcher() {
    // todo: замените код ниже, на свою реализацию, необходимо реализовать матчеры для поиска range-for без &
    return cxxForRangeStmt(
        hasLoopVariable(varDecl(hasType(qualType(isConstQualified(), unless(hasCanonicalType(referenceType())),
                                                 unless(hasCanonicalType(pointerType())))))
                            .bind("loopVar")));
}

// Конструктор принимает Rewriter для изменения кода.
ComplexConsumer::ComplexConsumer(Rewriter &Rewrite) : Handler(Rewrite) {
    // Создаем MatchFinder и добавляем матчеры.
    Finder.addMatcher(NvDtorMatcher(), &Handler);
    Finder.addMatcher(NoOverrideMatcher(), &Handler);
    Finder.addMatcher(NoRefConstVarInRangeLoopMatcher(), &Handler);
}

// Метод HandleTranslationUnit вызывается для каждого файла.
void ComplexConsumer::HandleTranslationUnit(ASTContext &Context) { Finder.matchAST(Context); }

std::unique_ptr<ASTConsumer> CodeRefactorAction::CreateASTConsumer(CompilerInstance &CI, StringRef file) {
    RewriterForCodeRefactor.setSourceMgr(CI.getSourceManager(), CI.getLangOpts());
    return std::make_unique<ComplexConsumer>(RewriterForCodeRefactor);
}

bool CodeRefactorAction::BeginSourceFileAction(CompilerInstance &CI) {
    // Инициализируем Rewriter для рефакторинга.
    RewriterForCodeRefactor.setSourceMgr(CI.getSourceManager(), CI.getLangOpts());
    return true;  // Возвращаем true, чтобы продолжить обработку файла.
}

void CodeRefactorAction::EndSourceFileAction() {
    // Применяем изменения в файле.
    if (RewriterForCodeRefactor.overwriteChangedFiles()) {
        llvm::errs() << "Error applying changes to files.\n";
    }
}

#include <gtest/gtest.h>

#include <clang/Rewrite/Core/Rewriter.h>
#include <clang/Tooling/Tooling.h>

#include "RefactorTool.h"

#include <vector>

using namespace clang;
using namespace clang::tooling;
using namespace clang::ast_matchers;

class TestRefactorAction : public clang::ASTFrontendAction {
public:
    TestRefactorAction(const std::string &origin, std::string &output) : origin_(origin), output_(output) {}

    std::unique_ptr<ASTConsumer> CreateASTConsumer(CompilerInstance &CI, StringRef file) override {
        rewriterForCodeRefactor_.setSourceMgr(CI.getSourceManager(), CI.getLangOpts());
        return std::make_unique<ComplexConsumer>(rewriterForCodeRefactor_);
    }

    bool BeginSourceFileAction(CompilerInstance &CI) override {
        rewriterForCodeRefactor_.setSourceMgr(CI.getSourceManager(), CI.getLangOpts());
        return true;
    }

    void EndSourceFileAction() override {
        auto &SM = rewriterForCodeRefactor_.getSourceMgr();
        auto fileID = SM.getMainFileID();

        const auto *buf = rewriterForCodeRefactor_.getRewriteBufferFor(fileID);

        if (buf) {
            output_ = std::string(buf->begin(), buf->end());
        } else {
            output_ = origin_;
        }
    }

private:
    clang::Rewriter rewriterForCodeRefactor_;
    std::string origin_;
    std::string &output_;
};

static std::string runRefactor(const std::string &code) {
    std::string output;

    bool ok = runToolOnCode(std::make_unique<TestRefactorAction>(code, output), code);

    EXPECT_TRUE(ok);

    return output;
}

struct TestParams {
    std::string input;
    std::string expected;
};

std::vector<TestParams> vdtorTestParams = {{R"(
            struct Base {
                ~Base() {}
            };

            struct Derived : Base {};
            )",

                                            R"(
            struct Base {
                virtual ~Base() {}
            };

            struct Derived : Base {};
            )"},
                                           {R"(
            struct Base {
                virtual ~Base() {}
            };

            struct BaseWithoutDerived {
                ~BaseWithoutDerived() {}
            };

            struct Derived : Base {};
            )",

                                            R"(
            struct Base {
                virtual ~Base() {}
            };

            struct BaseWithoutDerived {
                ~BaseWithoutDerived() {}
            };

            struct Derived : Base {};
            )"}};

class VirtualDtorTest : public ::testing::TestWithParam<TestParams> {};

TEST_P(VirtualDtorTest, AddsVirtualToBaseDestructor) {
    auto result = runRefactor(GetParam().input);
    EXPECT_EQ(result, GetParam().expected);
}

INSTANTIATE_TEST_SUITE_P(VirtualDtor, VirtualDtorTest, ::testing::ValuesIn(vdtorTestParams));

std::vector<TestParams> overrideTestParams = {{R"(
            #include <string>

            class Base {
            public:
                virtual void foo();
                virtual void foo(float a) const;
                virtual void foo(int a, std::string b);
            };

            class Derived : public Base {
            public:
                void foo();
                void foo(float a) const;
                void foo(int a, std::string b);
            };
            )",

                                               R"(
            #include <string>

            class Base {
            public:
                virtual void foo();
                virtual void foo(float a) const;
                virtual void foo(int a, std::string b);
            };

            class Derived : public Base {
            public:
                void foo() override;
                void foo(float a) const override;
                void foo(int a, std::string b) override;
            };
            )"},
                                              {R"(
            #include <string>

            class Base {
            public:
                virtual void foo();
                virtual void foo(float a) const;
                virtual void foo(int a, std::string b);
            };

            class Derived : public Base {
            public:
                void foo() override;
                void foo(float a) const override;
                void foo(int a, std::string b) override;
            };

            class DerivedWithoutBase {
            public:
                void foo();
                void foo(float a) const;
                void foo(int a, std::string b);
            };
            )",

                                               R"(
            #include <string>

            class Base {
            public:
                virtual void foo();
                virtual void foo(float a) const;
                virtual void foo(int a, std::string b);
            };

            class Derived : public Base {
            public:
                void foo() override;
                void foo(float a) const override;
                void foo(int a, std::string b) override;
            };

            class DerivedWithoutBase {
            public:
                void foo();
                void foo(float a) const;
                void foo(int a, std::string b);
            };
            )"}};

class OverrideTest : public ::testing::TestWithParam<TestParams> {};

TEST_P(OverrideTest, AddsOverrideKeyword) {
    auto result = runRefactor(GetParam().input);
    EXPECT_EQ(result, GetParam().expected);
}

INSTANTIATE_TEST_SUITE_P(Override, OverrideTest, ::testing::ValuesIn(overrideTestParams));

std::vector<TestParams> rangeForTestParams = {{
                                                  R"(
            #include <vector>

            struct A {};

            void f() {
                std::vector<A> v;
                for (const A a : v) {}
                for (const auto a : v) {}
                for (A a : v) {}
                for (auto a : v) {}
            }
            )",

                                                  R"(
            #include <vector>

            struct A {};

            void f() {
                std::vector<A> v;
                for (const A& a : v) {}
                for (const auto& a : v) {}
                for (A a : v) {}
                for (auto a : v) {}
            }
            )"},

                                              {
                                                  R"(
            #include <vector>

            struct A {};

            void f() {
                std::vector<A> v;
                for (const A& a : v) {}
                for (A& a : v) {}

                std::vector<A*> p;
                for (const auto a : p) {}
                for (const A* a : p) {}

                std::vector<int> i;
                for (const int a : i) {}
                for (const auto a : i) {}
            }
            )",

                                                  R"(
            #include <vector>

            struct A {};

            void f() {
                std::vector<A> v;
                for (const A& a : v) {}
                for (A& a : v) {}

                std::vector<A*> p;
                for (const auto a : p) {}
                for (const A* a : p) {}

                std::vector<int> i;
                for (const int a : i) {}
                for (const auto a : i) {}
            }
            )"}};

class RangeForTest : public ::testing::TestWithParam<TestParams> {};

TEST_P(RangeForTest, AddsReferenceToLoopVar) {
    auto result = runRefactor(GetParam().input);
    EXPECT_EQ(result, GetParam().expected);
}

INSTANTIATE_TEST_SUITE_P(RangeFor, RangeForTest, ::testing::ValuesIn(rangeForTestParams));

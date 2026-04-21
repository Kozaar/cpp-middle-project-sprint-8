# Применение инструментов анализа

## Анализа утечек памяти

### До рефакторинга

=================================================================  
==25050==ERROR: AddressSanitizer: new-delete-type-mismatch on 0x7b68e6be0010 in thread T0:  
  object passed to delete has wrong type:  
  size of the allocated type:   8 bytes;  
  size of the deallocated type: 1 bytes.  
    #0 0x7f48e7ff63fb in operator delete(void*, unsigned long) ../../../../src/libsanitizer/asan/asan_new_delete.cpp:155  
    #1 0x56017faf228c in main tests/tests_data/leak_example.cpp:18  
    #2 0x7f48e792c577  (/lib/x86_64-linux-gnu/libc.so.6+0x2a577) (BuildId: ae7440bbdce614e0e79280c3b2e45b1df44e639c)  
    #3 0x7f48e792c63a in __libc_start_main (/lib/x86_64-linux-gnu/libc.so.6+0x2a63a) (BuildId: ae7440bbdce614e0e79280c3b2e45b1df44e639c)  
    #4 0x56017faf2164 in _start (/workspaces/cpp-middle-project-sprint-8/leak+0x1164) (BuildId: 27c43721f0d1aa9388ec4cab53b65a51dd151216)  

0x7b68e6be0010 is located 0 bytes inside of 8-byte region [0x7b68e6be0010,0x7b68e6be0018)  
allocated by thread T0 here:  
    #0 0x7f48e7ff52db in operator new(unsigned long) ../../../../src/libsanitizer/asan/asan_new_delete.cpp:86  
    #1 0x56017faf2243 in main tests/tests_data/leak_example.cpp:17  
    #2 0x7f48e792c577  (/lib/x86_64-linux-gnu/libc.so.6+0x2a577) (BuildId: ae7440bbdce614e0e79280c3b2e45b1df44e639c)  
    #3 0x7f48e792c63a in __libc_start_main (/lib/x86_64-linux-gnu/libc.so.6+0x2a63a) (BuildId: ae7440bbdce614e0e79280c3b2e45b1df44e639c)  
    #4 0x56017faf2164 in _start (/workspaces/cpp-middle-project-sprint-8/leak+0x1164) (BuildId: 27c43721f0d1aa9388ec4cab53b65a51dd151216)  

SUMMARY: AddressSanitizer: new-delete-type-mismatch tests/tests_data/leak_example.cpp:18 in main  
==25050==HINT: if you don't care about these errors you may set ASAN_OPTIONS=new_delete_type_mismatch=0  
==25050==ABORTING  

### Рефакторинг

/workspaces/cpp-middle-project-sprint-8/tests/tests_data/   leak_example.cpp:5:5: remark: Объявлен деструктор  
&nbsp;&nbsp;&nbsp;&nbsp;5&nbsp;|&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;~Base()&nbsp;{}&nbsp;&nbsp;//&nbsp;Невиртуальный  
&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;|&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;^&nbsp;&nbsp;


### После рефакторинга утечек нет


## Профилирование производительности

### До рефакторинга

2963,36,msec,task-clock,2963362784,100,00,0,CPUs utilized  

  23,84%  test     test              [.] main  
  12,10%  test     libc-2.31.so      [.] __memset_avx2_unaligned_erms  
   8,98%  test     test              [.] std::vector<HeavyObject, std::allocator<HeavyObject> >::~vector   
   8,87%  test     [unknown]         [k] 0xffffffffa20a2c99  
   5,50%  test     [unknown]         [k] 0xffffffffa2da1e05  

### Рефакторинг

/workspaces/cpp-middle-project-sprint-8/tests/tests_data/perf_example.cpp:10:21: remark: Объявлена переменная  
&nbsp;&nbsp;&nbsp;10&nbsp;|&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;for&nbsp;(const&nbsp;auto&nbsp;obj&nbsp;:&nbsp;vec)&nbsp;{&nbsp;&nbsp;//&nbsp;Копирование&nbsp;без&nbsp;&  
&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;|&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;^  

### После рефакторинга

1731,70,msec,task-clock,1731701058,100,00,0,CPUs utilized  

   23,91%  test     test              [.] main  
   11,48%  test     libc-2.31.so      [.] __memset_avx2_unaligned_erms  
   9,18%  test     [unknown]         [k] 0xffffffffa20a2c99  
   7,41%  test     [unknown]         [k] 0xffffffffa2da1e05  
   6,46%  test     [unknown]         [k] 0xffffffffa26a2ae7  
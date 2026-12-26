# Test programs for lesson 29. Copied to 0x400000 and run in ring 3.

.section .rodata

# Checks that ring 3 code runs: the main thread prints this counter.
.global user_count, user_count_end
user_count:
1:  incq 0x401000                      # add 1 to the counter in the data page
    jmp 1b                             # back to label 1
user_count_end:

# Checks that ring 3 can't read the kernel: should page fault.
.global user_bad, user_bad_spin, user_bad_end
user_bad:
    movabs $0xffffffff80000000, %rbx   # rbx = address of the kernel's first byte
    mov (%rbx), %rax                   # read it -> page fault
user_bad_spin:
    jmp user_bad_spin                  # the test resumes the program here after the fault
user_bad_end:


.global user_hello, user_hello_end
user_hello:
    mov $1, %rax
    lea 1f(%rip), %rdi
    mov $(2f - 1f), %rsi
    syscall
    mov %rax, 0x401000
    mov $60, %rax
    mov $42, %rdi
    syscall
    incq 0x401000
3:  jmp 3b
1:  .ascii "hello from ring 3!\n"
2:
user_hello_end:

# Tests syscalls for lesson 30: write (valid, kernel addr, boundary cross),
# unknown syscall, register preservation, and exit. Writes results to 0x401000..0x401030.
.global user_syscall_test, user_syscall_test_end
user_syscall_test:
    mov $0x12345678, %rbx

    # 1. Valid write -> results[0] = 13
    mov $1, %rax
    lea 1f(%rip), %rdi
    mov $(2f - 1f), %rsi
    syscall
    mov %rax, 0x401000

    # 2. Kernel address write -> results[1] = -1
    mov $1, %rax
    movabs $0xffffffff80000000, %rdi
    mov $8, %rsi
    syscall
    mov %rax, 0x401008

    # 3. Boundary-crossing write -> results[2] = -1
    mov $1, %rax
    movabs $0x00007fffffffffff, %rdi
    mov $2, %rsi
    syscall
    mov %rax, 0x401010

    # 4. Unknown syscall -> results[3] = -1
    mov $999, %rax
    syscall
    mov %rax, 0x401018

    # 5. rbx survived all syscalls -> results[4] = 0x12345678
    mov %rbx, 0x401020

    # 6. Signal done, wait for test to read results (0x401038), then exit(0).
    movq $1, 0x401030
4:  cmpq $0, 0x401038
    je 4b
    mov $60, %rax
    mov $0, %rdi
    syscall
    movq $1, 0x401028
3:  jmp 3b
1:  .ascii "hi from test\n"
2:
user_syscall_test_end:

# Tests processes and getpid (syscall 39). Two entry points in one code page so
# two threads in the same process can each record their PID without colliding.
# Both wait for the test to set 0x401020 before calling exit(0).
.global user_getpid, user_getpid_2, user_getpid_end
user_getpid:
    mov $39, %rax
    syscall
    mov %rax, 0x401000
    movq $1, 0x401008
3:  cmpq $0, 0x401020
    je 3b
    mov $60, %rax
    mov $0, %rdi
    syscall
1:  jmp 1b

user_getpid_2:
    mov $39, %rax
    syscall
    mov %rax, 0x401010
    movq $1, 0x401018
4:  cmpq $0, 0x401020
    je 4b
    mov $60, %rax
    mov $0, %rdi
    syscall
2:  jmp 2b
user_getpid_end:

# Step 4 test: touches demand-paged stack across 3 pages (none mapped up front)
# and reads/writes a demand-paged zeroed region at 0x602000.
.global user_demand_test, user_demand_test_end
user_demand_test:
    # 1. Grow stack across 3 pages: 0x7FF000, 0x7FE000, 0x7FD000
    pushq $0x1111
    sub $8192, %rsp
    pushq $0x2222
    popq %rax
    mov %rax, 0x401000                 # results[0] = 0x2222 (deep stack page worked)

    # 2. Read unmapped demand-zero region at 0x602000 -> must be 0
    mov 0x602000, %rax
    mov %rax, 0x401008                 # results[1] = 0 (zeroed frame)

    # 3. Write & read back at 0x602000
    mov $0xcafebabe, %eax
    mov %rax, 0x602000
    mov 0x602000, %rax
    mov %rax, 0x401010                 # results[2] = 0xcafebabe

    # Signal done, wait for test to read results, then exit(0)
    movq $1, 0x401018
1:  cmpq $0, 0x401020
    je 1b
    mov $60, %rax
    mov $0, %rdi
    syscall
2:  jmp 2b
user_demand_test_end:

# Step 4 test: writes to guard page (0x7EFF00, just below stack region 0x7F0000).
.global user_stack_overflow, user_stack_overflow_end
user_stack_overflow:
    movq $0xdead, 0x7eff00             # hits unmapped guard page -> must be killed
1:  jmp 1b
user_stack_overflow_end:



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

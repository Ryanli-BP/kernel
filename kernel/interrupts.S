.section .text

.macro ISR_NOERR n      # CPU pushed no error code
isr\n:
    pushq $0            # fake error code
    pushq $\n           # vector
    jmp isr_common
.endm

.macro ISR_ERR n        # CPU already pushed an error code
isr\n:
    pushq $\n           # vector
    jmp isr_common
.endm

ISR_NOERR 0     # divide error
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3     # breakpoint
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6     # invalid opcode
ISR_NOERR 7
ISR_ERR   8     # double fault
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13    # general protection
ISR_ERR   14    # page fault
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERR   21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_ERR   29
ISR_ERR   30
ISR_NOERR 31

.irp n, 32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47     # IRQs
    ISR_NOERR \n
.endr

isr_common:
    pushq %rax
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    pushq %rbp
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    cld                     # C++ expects the direction flag clear
    mov %rsp, %rdi          # rdi = 1st argument = InterruptFrame* (rsp points at saved r15)
    call interrupt_dispatch
    mov %rax, %rsp          # rax = return value = InterruptFrame* to resume

    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rbp
    popq %rdi
    popq %rsi
    popq %rdx
    popq %rcx
    popq %rbx
    popq %rax

    add $16, %rsp           # skip vector and error code
    iretq                   # pops rip, cs, rflags, rsp, ss

.section .rodata
.global isr_stub_table
isr_stub_table:             # const uint64_t isr_stub_table[48]
.irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47
    .quad isr\n
.endr

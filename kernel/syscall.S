.section .text

# The syscall instruction jumps here (LSTAR will hold this address).
# On arrival: ring 0, rcx = return address, r11 = user rflags, IF = 0,
# rsp = still the user thread's stack, gs base = still the user thread's.
.global syscall_entry
syscall_entry:
    swapgs                  # gs base = this core's per-CPU struct
    mov %rsp, %gs:8         # per-CPU user_rsp = the user thread's rsp
    mov %gs:0, %rsp         # rsp = per-CPU kernel_stack = this thread's stack_top
    pushq %gs:8             # user thread's rsp, copied out of the per-CPU struct
    swapgs                  # restore gs immediately (while IF = 0) so it never gets out of sync
    pushq %rcx              # return address (the syscall instruction put it in rcx)
    pushq %r11              # user rflags (the syscall instruction put them in r11)
    pushq %rax              # syscall number; the handler will overwrite this with the result
    pushq %rbx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    pushq %rbp
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    cld                     # C++ expects the direction flag clear
    sti                     # interrupts back on: everything is saved on the kernel stack
    mov %rsp, %rdi          # rdi = 1st argument = SyscallFrame* (rsp points at saved r15)
    call syscall_handler
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r10
    popq %r9
    popq %r8
    popq %rbp
    popq %rdi
    popq %rsi
    popq %rdx
    popq %rbx
    popq %rax
    popq %r11
    popq %rcx
    cli
    popq %rsp
    sysretq

.text
.globl memory_call_thunk
.def memory_call_thunk; .scl 2; .type 32; .endef
.seh_proc memory_call_thunk
memory_call_thunk:
        pushq %rbp
        .seh_pushreg %rbp
        pushq %rbx
        .seh_pushreg %rbx
        pushq %rsi
        .seh_pushreg %rsi
        pushq %rdi
        .seh_pushreg %rdi
        subq $8, %rsp
        .seh_stackalloc 8
        movq %rsp, %rbp
        .seh_setframe %rbp, 0
        .seh_endprologue
        movq %rcx, %rbx
        movq 80(%rbx), %rcx
        leaq 32(,%rcx,8), %rax
        addq $15, %rax
        andq $-16, %rax
        subq %rax, %rsp
        movq 72(%rbx), %rsi
        leaq 32(%rsp), %rdi
        rep movsq
        movq 40(%rbx), %xmm0
        movq 48(%rbx), %xmm1
        movq 56(%rbx), %xmm2
        movq 64(%rbx), %xmm3
        movq 8(%rbx), %rcx
        movq 16(%rbx), %rdx
        movq 24(%rbx), %r8
        movq 32(%rbx), %r9
        callq *(%rbx)
        movq %xmm0, 88(%rbx)
        movq %rbp, %rsp
        addq $8, %rsp
        popq %rdi
        popq %rsi
        popq %rbx
        popq %rbp
        retq
.seh_endproc

.text
.globl natives_entry_filter_83
.globl natives_entry_filter_84
.globl natives_entry_filter_18e

natives_entry_filter_83:
        leaq -2(%rsi), %rax
        movq %rax, %rcx
        shrq $12, %rcx
        xorq %rax, %rcx
        andl $0xFFFF, %ecx
        leaq natives_entry_bits(%rip), %rax
        btq %rcx, (%rax)
        jc natives_entry_slow
        jmpq *natives_entry_handlers(%rip)

natives_entry_filter_84:
        leaq -2(%rsi), %rax
        movq %rax, %rcx
        shrq $12, %rcx
        xorq %rax, %rcx
        andl $0xFFFF, %ecx
        leaq natives_entry_bits(%rip), %rax
        btq %rcx, (%rax)
        jc natives_entry_slow
        jmpq *natives_entry_handlers+8(%rip)

natives_entry_filter_18e:
        leaq -2(%rsi), %rax
        movq %rax, %rcx
        shrq $12, %rcx
        xorq %rax, %rcx
        andl $0xFFFF, %ecx
        leaq natives_entry_bits(%rip), %rax
        btq %rcx, (%rax)
        jc natives_entry_slow
        jmpq *natives_entry_handlers+16(%rip)

natives_entry_slow:
        pushq %rcx
        pushq %rdx
        pushq %r8
        pushq %r9
        pushq %r10
        pushq %rax
        pushq %r11
        subq $136, %rsp
        movdqu %xmm0, 32(%rsp)
        movdqu %xmm1, 48(%rsp)
        movdqu %xmm2, 64(%rsp)
        movdqu %xmm3, 80(%rsp)
        movdqu %xmm4, 96(%rsp)
        movdqu %xmm5, 112(%rsp)
        leaq -2(%rsi), %rcx
        movq %rbp, %rdx
        leaq 240(%rsp), %r8
        movl %ebx, %r9d
        callq natives_entry_hook
        movq %rax, %r11
        movdqu 32(%rsp), %xmm0
        movdqu 48(%rsp), %xmm1
        movdqu 64(%rsp), %xmm2
        movdqu 80(%rsp), %xmm3
        movdqu 96(%rsp), %xmm4
        movdqu 112(%rsp), %xmm5
        addq $136, %rsp
        addq $8, %rsp
        popq %rax
        popq %r10
        popq %r9
        popq %r8
        popq %rdx
        popq %rcx
        jmpq *%r11

; call_thunks.asm - where MinHook sends the game functions under inspection: their arguments go to C++, then they run.
;
; Each thunk loads its slot number and goes to inspect_common, which saves every register that can hold an argument in
; the Windows x64 convention (rcx, rdx, r8, r9, xmm0 to xmm5), calls dtvr_inspect_call(slot, integer arguments),
; restores them and jumps to the original function through its trampoline. The stack is as the caller left it, so the function
; works as before whatever its signature.

EXTERN dtvr_inspect_call:PROC
EXTERN dtvr_inspect_trampolines:QWORD

INTEGERS  EQU 32    ; after the 32 bytes of shadow space for the call
VECTORS   EQU 80    ; after four integers and the slot number; a multiple of 16
FRAME_SIZE EQU 184  ; entry rsp is 8 past a multiple of 16, so this makes it aligned

.code

inspect_common PROC FRAME
    sub rsp, FRAME_SIZE
    .allocstack FRAME_SIZE
    .endprolog
    mov [rsp + INTEGERS], rcx
    mov [rsp + INTEGERS + 8], rdx
    mov [rsp + INTEGERS + 16], r8
    mov [rsp + INTEGERS + 24], r9
    mov [rsp + INTEGERS + 32], rax
    movdqa [rsp + VECTORS], xmm0
    movdqa [rsp + VECTORS + 16], xmm1
    movdqa [rsp + VECTORS + 32], xmm2
    movdqa [rsp + VECTORS + 48], xmm3
    movdqa [rsp + VECTORS + 64], xmm4
    movdqa [rsp + VECTORS + 80], xmm5
    mov rcx, rax
    lea rdx, [rsp + INTEGERS]
    call dtvr_inspect_call
    movdqa xmm0, [rsp + VECTORS]
    movdqa xmm1, [rsp + VECTORS + 16]
    movdqa xmm2, [rsp + VECTORS + 32]
    movdqa xmm3, [rsp + VECTORS + 48]
    movdqa xmm4, [rsp + VECTORS + 64]
    movdqa xmm5, [rsp + VECTORS + 80]
    mov rcx, [rsp + INTEGERS]
    mov rdx, [rsp + INTEGERS + 8]
    mov r8, [rsp + INTEGERS + 16]
    mov r9, [rsp + INTEGERS + 24]
    mov rax, [rsp + INTEGERS + 32]
    add rsp, FRAME_SIZE
    lea r10, dtvr_inspect_trampolines
    jmp qword ptr [r10 + rax * 8]
inspect_common ENDP

THUNK MACRO slot
dtvr_inspect_thunk_&slot& PROC
    mov eax, slot
    jmp inspect_common
dtvr_inspect_thunk_&slot& ENDP
ENDM

THUNK 0
THUNK 1
THUNK 2
THUNK 3
THUNK 4
THUNK 5

END

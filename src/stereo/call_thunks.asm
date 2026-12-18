; call_thunks.asm - where MinHook sends the game functions under inspection: their arguments go to C++, then they run.
;
; Each thunk pushes its slot number and goes to inspect_common, which saves every register a called function may change,
; calls dtvr_inspect_call(slot, integer arguments), restores them and goes to the original function through its
; trampoline. The stack and the registers are then as they were, so the function works as before whatever its signature.
; It may also be a piece the compiler split off a function: the game jumps to it, with the stack aligned otherwise than
; after a call, and with values in any register.

EXTERN dtvr_inspect_call:PROC
EXTERN dtvr_inspect_trampolines:QWORD

INTEGERS   EQU 32   ; after the 32 bytes of shadow space for the call
VECTORS    EQU 96   ; after seven integers; a multiple of 16
FRAME_SIZE EQU 192  ; after six vectors

.code

inspect_common PROC FRAME
    .allocstack 8  ; the slot number the thunk pushed
    push rbp
    .pushreg rbp
    mov rbp, rsp
    .setframe rbp, 0
    .endprolog
    sub rsp, FRAME_SIZE
    and rsp, -16
    mov [rsp + INTEGERS], rcx
    mov [rsp + INTEGERS + 8], rdx
    mov [rsp + INTEGERS + 16], r8
    mov [rsp + INTEGERS + 24], r9
    mov [rsp + INTEGERS + 32], rax
    mov [rsp + INTEGERS + 40], r10
    mov [rsp + INTEGERS + 48], r11
    movdqa [rsp + VECTORS], xmm0
    movdqa [rsp + VECTORS + 16], xmm1
    movdqa [rsp + VECTORS + 32], xmm2
    movdqa [rsp + VECTORS + 48], xmm3
    movdqa [rsp + VECTORS + 64], xmm4
    movdqa [rsp + VECTORS + 80], xmm5
    mov rcx, [rbp + 8]
    lea rdx, [rsp + INTEGERS]
    call dtvr_inspect_call
    mov rax, [rbp + 8]  ; the trampoline takes the place of the slot number, for ret to go to
    lea r10, dtvr_inspect_trampolines
    mov rax, [r10 + rax * 8]
    mov [rbp + 8], rax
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
    mov r10, [rsp + INTEGERS + 40]
    mov r11, [rsp + INTEGERS + 48]
    mov rsp, rbp
    pop rbp
    ret
inspect_common ENDP

THUNK MACRO slot
dtvr_inspect_thunk_&slot& PROC
    push slot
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

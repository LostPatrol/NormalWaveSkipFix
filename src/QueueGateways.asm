; Observe the exact preparation and success sites while preserving stock arguments.
OPTION CASEMAP:NONE

EXTERN NwfPrepareReturn:QWORD
EXTERN NwfSuccessReturn:QWORD
EXTERN NwfPrepareTrampoline:QWORD
EXTERN NwfSuccessTrampoline:QWORD
EXTERN NwfOnPrepare:PROC
EXTERN NwfOnSuccess:PROC
PUBLIC NwfPrepareGateway
PUBLIC NwfSuccessGateway

.code

; Unrelated factory queries take a register-only tail call.
NwfPrepareGateway PROC
    mov r10, qword ptr [rsp]
    cmp r10, qword ptr [NwfPrepareReturn]
    je PrepareObserved
    jmp qword ptr [NwfPrepareTrampoline]
NwfPrepareGateway ENDP

; RDI is the spawn manager and RSI is the queue slot in the audited native frame.
PrepareObserved PROC FRAME
    sub rsp, 48h
    .allocstack 48h
    .endprolog
    mov qword ptr [rsp+20h], rcx
    mov qword ptr [rsp+28h], rdx
    mov qword ptr [rsp+30h], r8
    mov qword ptr [rsp+38h], r9
    mov rcx, rdi
    mov rdx, rsi
    call NwfOnPrepare
    mov rcx, qword ptr [rsp+20h]
    mov rdx, qword ptr [rsp+28h]
    mov r8, qword ptr [rsp+30h]
    mov r9, qword ptr [rsp+38h]
    add rsp, 48h
    jmp qword ptr [NwfPrepareTrampoline]
PrepareObserved ENDP

; The class getter is shared with other game paths.
NwfSuccessGateway PROC
    mov r10, qword ptr [rsp]
    cmp r10, qword ptr [NwfSuccessReturn]
    je SuccessObserved
    jmp qword ptr [NwfSuccessTrampoline]
NwfSuccessGateway ENDP

; The original queue calls this getter only after a non-null factory result.
SuccessObserved PROC FRAME
    sub rsp, 48h
    .allocstack 48h
    .endprolog
    mov qword ptr [rsp+20h], rcx
    mov qword ptr [rsp+28h], rdx
    mov qword ptr [rsp+30h], r8
    mov qword ptr [rsp+38h], r9
    mov rcx, rdi
    mov rdx, rsi
    call NwfOnSuccess
    mov rcx, qword ptr [rsp+20h]
    mov rdx, qword ptr [rsp+28h]
    mov r8, qword ptr [rsp+30h]
    mov r9, qword ptr [rsp+38h]
    add rsp, 48h
    jmp qword ptr [NwfSuccessTrampoline]
SuccessObserved ENDP

END

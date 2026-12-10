; Synthesize the stock nonvolatile queue registers and a reviewed call return address.
OPTION CASEMAP:NONE

EXTERN NwfPrepareReturn:QWORD
EXTERN NwfSuccessReturn:QWORD
EXTERN NwfPrepareGateway:PROC
EXTERN NwfSuccessGateway:PROC
PUBLIC TestPrepareCall
PUBLIC TestSuccessCall

.code

; Exercise one exact caller and one unrelated call with identical stock arguments.
GatewayTest MACRO Name, Gate, Site
    LOCAL ReturnSite
Name PROC FRAME
    push rdi
    .pushreg rdi
    push rsi
    .pushreg rsi
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    lea rax, ReturnSite
    xor r11d, r11d
    test r8b, r8b
    cmovz rax, r11
    mov qword ptr [Site], rax
    mov rdi, rcx
    mov rsi, rdx
    mov ecx, 11
    mov edx, 22
    mov r8d, 33
    mov r9d, 44
    call Gate
ReturnSite:
    add rsp, 28h
    pop rsi
    pop rdi
    ret
Name ENDP
ENDM

GatewayTest TestPrepareCall, NwfPrepareGateway, NwfPrepareReturn
GatewayTest TestSuccessCall, NwfSuccessGateway, NwfSuccessReturn
END

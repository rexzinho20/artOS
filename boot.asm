[BITS 16]
[ORG 0x7c00]

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00

    mov ax, 0x1000
    mov es, ax
    xor bx, bx
    mov si, 1

read_loop:
%ifdef SECTORS
    cmp si, SECTORS+1
    jae load_done
%else
    cmp si, 144
    jae load_done
%endif

    mov ax, si
    dec ax
    xor dx, dx
    mov cx, 36
    div cx
    mov ch, al

    mov ax, si
    dec ax
    xor dx, dx
    mov cx, 18
    div cx
    mov dh, al
    and dh, 1
    mov cl, dl
    inc cl

    mov dl, 0
    mov dh, dh
    mov ah, 2
    mov al, 1
    int 13h
    jc disk_error

    inc si
    mov ax, es
    add ax, 0x20
    mov es, ax
    xor bx, bx
    jmp read_loop

disk_error:
    mov si, disk_msg
print_error:
    lodsb
    test al, al
    jz halt
    mov ah, 0x0e
    mov bh, 0
    int 10h
    jmp print_error

halt:
    hlt
    jmp halt

load_done:
    in al, 0x92
    or al, 2
    out 0x92, al
    mov ax, 0x2401
    int 15h

    cli
    lgdt [gdt_desc]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp dword 0x08:0x00010000

disk_msg db "Erro ao ler o disquete", 0

align 8
gdt:
    dq 0
    dw 0xffff, 0x0000
    db 0, 0x9a, 0xcf, 0
    dw 0xffff, 0x0000
    db 0, 0x92, 0xcf, 0

gdt_desc:
    dw gdt_desc-gdt-1
    dd gdt

times 510-($-$$) db 0
dw 0xaa55

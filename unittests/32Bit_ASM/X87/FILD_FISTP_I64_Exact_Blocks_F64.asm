%ifdef CONFIG
{
  "RegData": {
    "RBX": "0x0",
    "RCX": "0x00ca00d8",
    "RDX": "0x00b800e6",
    "RSI": "0x3e8"
  },
  "Env": { "FEX_X87REDUCEDPRECISION" : "1" },
  "Mode": "32BIT"
}
%endif

; fild m64 and fistp m64 in different blocks: a branch target starts a new
; block, whose x87 stack is read back from the context. Delphi's Move copies
; 8 bytes this way around a branch or a loop. EBX collects every wrong bit.
; After unittests/ASM/X87_F64/FILD_FISTP_I64_Exact_Blocks_F64.asm by intraducine.

%macro compare 2 ; offset of the source, offset of the copy
  mov eax, [edi + %1]
  xor eax, [edi + %2]
  or ebx, eax
  mov eax, [edi + %1 + 4]
  xor eax, [edi + %2 + 4]
  or ebx, eax
%endmacro

mov edi, 0xe0000000
xor ebx, ebx
mov dword [edi + 8 * 0], 0x320300a8
mov dword [edi + 8 * 0 + 4], 0x84280002
mov dword [edi + 8 * 1], 0x003a0043
mov dword [edi + 8 * 1 + 4], 0x0047005c
mov dword [edi + 8 * 2], 0x0065006d
mov dword [edi + 8 * 2 + 4], 0x005c0073

; fild, a branch, fistp
fild qword [edi + 8 * 0]
test edi, edi
jz .a
nop
.a:
fistp qword [edi + 8 * 3]
compare 8 * 0, 8 * 3

; Delphi's small Move: two loads, a branch, the stores in reverse
fild qword [edi + 8 * 1]
fild qword [edi + 8 * 2]
test edi, edi
jz .b
nop
.b:
fistp qword [edi + 8 * 5]
fistp qword [edi + 8 * 4]
compare 8 * 1, 8 * 4
compare 8 * 2, 8 * 5

; Delphi's large Move: the first value loaded before a loop, stored after it
fild qword [edi + 8 * 0]
mov ebp, 1
.loop:
fild qword [edi + 8 * ebp]
fistp qword [edi + 8 * 6]
inc ebp
cmp ebp, 3
jl .loop
fistp qword [edi + 8 * 7]
compare 8 * 2, 8 * 6
compare 8 * 0, 8 * 7

; A changed value goes through the double: fild, a branch, twice the value, fistp rounds.
fild qword [edi + 8 * 2]
test edi, edi
jz .c
nop
.c:
fadd st0, st0
fistp qword [edi + 8 * 8]
mov ecx, [edi + 8 * 8]
mov edx, [edi + 8 * 8 + 4]

; The integer of an earlier fild left in the slot is not used for another value.
fild qword [edi + 8 * 0]
test edi, edi
jz .d
nop
.d:
fstp st0
mov dword [edi + 8 * 9], 0
mov dword [edi + 8 * 9 + 4], 0x408f4000 ; 1000.0
fld qword [edi + 8 * 9]
test edi, edi
jz .e
nop
.e:
fistp qword [edi + 8 * 10]
mov esi, [edi + 8 * 10]
or ebx, [edi + 8 * 10 + 4]

hlt

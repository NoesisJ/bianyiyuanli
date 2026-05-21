.data
__newline: .asciiz "\n"
__ret: .word 0
global_c: .word 0

.text
.globl main
main:
  j main_start
main_start:
  li $t0, 65
  sw $t0, global_c
  li $a0, 65
  li $v0, 1
  syscall
  la $a0, __newline
  li $v0, 4
  syscall
  li $v0, 10
  syscall

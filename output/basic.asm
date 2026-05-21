.data
__newline: .asciiz "\n"
__ret: .word 0
global_x: .word 0
global_y: .word 0

.text
.globl main
main:
  j main_start
main_start:
  li $t0, 7
  sw $t0, global_x
  li $t0, 11
  sw $t0, global_y
  li $a0, 11
  li $v0, 1
  syscall
  la $a0, __newline
  li $v0, 4
  syscall
  li $v0, 10
  syscall

.data
__newline: .asciiz "\n"
__ret: .word 0
global_x: .word 0
t1: .word 0

.text
.globl main
main:
  j main_start
main_start:
  li $v0, 5
  syscall
  sw $v0, global_x
  lw $t0, global_x
  li $t1, 1
  add $t2, $t0, $t1
  sw $t2, t1
  lw $a0, t1
  li $v0, 1
  syscall
  la $a0, __newline
  li $v0, 4
  syscall
  li $v0, 10
  syscall

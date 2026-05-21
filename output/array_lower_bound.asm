.data
__newline: .asciiz "\n"
__ret: .word 0
global_a: .space 400
global_s: .word 0

.text
.globl main
main:
  j main_start
main_start:
  li $t0, 1
  la $t9, global_a
  li $t8, 0
  sll $t8, $t8, 2
  add $t9, $t9, $t8
  sw $t0, 0($t9)
  li $t0, 2
  la $t9, global_a
  li $t8, 1
  sll $t8, $t8, 2
  add $t9, $t9, $t8
  sw $t0, 0($t9)
  li $t0, 3
  la $t9, global_a
  li $t8, 2
  sll $t8, $t8, 2
  add $t9, $t9, $t8
  sw $t0, 0($t9)
  li $t0, 6
  sw $t0, global_s
  li $a0, 6
  li $v0, 1
  syscall
  la $a0, __newline
  li $v0, 4
  syscall
  li $v0, 10
  syscall

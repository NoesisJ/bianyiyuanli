.data
__newline: .asciiz "\n"
__ret: .word 0
global_p_x: .word 0
global_x: .word 0

.text
.globl main
main:
  j main_start
global_p:
  li $t0, 2
  sw $t0, global_p_x
  li $a0, 2
  li $v0, 1
  syscall
  la $a0, __newline
  li $v0, 4
  syscall
  jr $ra
main_start:
  li $t0, 1
  sw $t0, global_x
  addiu $sp, $sp, -4
  lw $t0, global_p_x
  sw $t0, 0($sp)
  addiu $sp, $sp, -4
  sw $ra, 0($sp)
  jal global_p
  lw $ra, 0($sp)
  addiu $sp, $sp, 4
  lw $t0, 0($sp)
  sw $t0, global_p_x
  addiu $sp, $sp, 4
  lw $a0, global_x
  li $v0, 1
  syscall
  la $a0, __newline
  li $v0, 4
  syscall
  li $v0, 10
  syscall

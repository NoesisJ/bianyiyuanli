.data
__newline: .asciiz "\n"
__ret: .word 0
global_outer_acc: .word 0
global_outer_add_v: .word 0
global_outer_n: .word 0
global_outer_out: .word 0
global_x: .word 0
global_y: .word 0
t1: .word 0

.text
.globl main
main:
  j main_start
global_outer_add:
  lw $t0, global_outer_acc
  lw $t1, global_outer_add_v
  add $t2, $t0, $t1
  sw $t2, t1
  lw $t0, t1
  sw $t0, global_outer_acc
  jr $ra
global_outer:
  li $t0, 0
  sw $t0, global_outer_acc
  addiu $sp, $sp, -4
  lw $t0, global_outer_add_v
  sw $t0, 0($sp)
  lw $t0, global_outer_n
  sw $t0, global_outer_add_v
  addiu $sp, $sp, -4
  sw $ra, 0($sp)
  jal global_outer_add
  lw $ra, 0($sp)
  addiu $sp, $sp, 4
  lw $t0, 0($sp)
  sw $t0, global_outer_add_v
  addiu $sp, $sp, 4
  addiu $sp, $sp, -4
  lw $t0, global_outer_add_v
  sw $t0, 0($sp)
  li $t0, 3
  sw $t0, global_outer_add_v
  addiu $sp, $sp, -4
  sw $ra, 0($sp)
  jal global_outer_add
  lw $ra, 0($sp)
  addiu $sp, $sp, 4
  lw $t0, 0($sp)
  sw $t0, global_outer_add_v
  addiu $sp, $sp, 4
  lw $t0, global_outer_acc
  sw $t0, global_outer_out
  jr $ra
main_start:
  li $t0, 4
  sw $t0, global_x
  li $t0, 0
  sw $t0, global_y
  addiu $sp, $sp, -4
  lw $t0, global_outer_n
  sw $t0, 0($sp)
  addiu $sp, $sp, -4
  lw $t0, global_outer_out
  sw $t0, 0($sp)
  addiu $sp, $sp, -4
  lw $t0, global_outer_acc
  sw $t0, 0($sp)
  lw $t0, global_x
  sw $t0, global_outer_n
  lw $t0, global_y
  sw $t0, global_outer_out
  addiu $sp, $sp, -4
  sw $ra, 0($sp)
  jal global_outer
  lw $ra, 0($sp)
  addiu $sp, $sp, 4
  lw $t0, global_outer_out
  sw $t0, global_y
  lw $t0, 0($sp)
  sw $t0, global_outer_acc
  addiu $sp, $sp, 4
  lw $t0, 0($sp)
  sw $t0, global_outer_out
  addiu $sp, $sp, 4
  lw $t0, 0($sp)
  sw $t0, global_outer_n
  addiu $sp, $sp, 4
  lw $a0, global_y
  li $v0, 1
  syscall
  la $a0, __newline
  li $v0, 4
  syscall
  li $v0, 10
  syscall

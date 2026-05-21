.data
__newline: .asciiz "\n"
__ret: .word 0
global_ans: .word 0
global_fact_x: .word 0
global_n: .word 0
t1: .word 0
t2: .word 0
t3: .word 0

.text
.globl main
main:
  j main_start
global_fact:
  lw $t0, global_fact_x
  li $t1, 2
  slt $t2, $t0, $t1
  sw $t2, t1
  lw $t0, t1
  beq $t0, $zero, L_else_1
  li $t0, 1
  sw $t0, global_ans
  j L_end_2
L_else_1:
  lw $t0, global_fact_x
  li $t1, 1
  sub $t2, $t0, $t1
  sw $t2, t2
  addiu $sp, $sp, -4
  lw $t0, global_fact_x
  sw $t0, 0($sp)
  lw $t0, t2
  sw $t0, global_fact_x
  addiu $sp, $sp, -4
  sw $ra, 0($sp)
  jal global_fact
  lw $ra, 0($sp)
  addiu $sp, $sp, 4
  lw $t0, 0($sp)
  sw $t0, global_fact_x
  addiu $sp, $sp, 4
  lw $t0, global_ans
  lw $t1, global_fact_x
  mul $t2, $t0, $t1
  sw $t2, t3
  lw $t0, t3
  sw $t0, global_ans
L_end_2:
  jr $ra
main_start:
  li $t0, 5
  sw $t0, global_n
  addiu $sp, $sp, -4
  lw $t0, global_fact_x
  sw $t0, 0($sp)
  lw $t0, global_n
  sw $t0, global_fact_x
  addiu $sp, $sp, -4
  sw $ra, 0($sp)
  jal global_fact
  lw $ra, 0($sp)
  addiu $sp, $sp, 4
  lw $t0, 0($sp)
  sw $t0, global_fact_x
  addiu $sp, $sp, 4
  lw $a0, global_ans
  li $v0, 1
  syscall
  la $a0, __newline
  li $v0, 4
  syscall
  li $v0, 10
  syscall

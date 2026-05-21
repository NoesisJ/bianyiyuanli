.data
__newline: .asciiz "\n"
__ret: .word 0
global_i: .word 0
global_item_a: .word 0
global_nums: .space 400
global_sum: .word 0
t1: .word 0
t2: .word 0
t3: .word 0
t4: .word 0
t5: .word 0
t6: .word 0
t7: .word 0

.text
.globl main
main:
  j main_start
main_start:
  li $t0, 1
  sw $t0, global_i
  li $t0, 0
  sw $t0, global_sum
L_while_1:
  lw $t0, global_i
  li $t1, 4
  slt $t2, $t0, $t1
  sw $t2, t1
  lw $t0, t1
  beq $t0, $zero, L_end_2
  lw $t0, global_i
  li $t1, 2
  mul $t2, $t0, $t1
  sw $t2, t2
  lw $t0, global_i
  li $t1, 1
  sub $t2, $t0, $t1
  sw $t2, t3
  lw $t0, t2
  la $t9, global_nums
  lw $t8, t3
  sll $t8, $t8, 2
  add $t9, $t9, $t8
  sw $t0, 0($t9)
  lw $t0, global_i
  li $t1, 1
  sub $t2, $t0, $t1
  sw $t2, t4
  lw $t0, global_sum
  la $t9, global_nums
  lw $t8, t4
  sll $t8, $t8, 2
  add $t9, $t9, $t8
  lw $t1, 0($t9)
  add $t2, $t0, $t1
  sw $t2, t5
  lw $t0, t5
  sw $t0, global_sum
  lw $t0, global_i
  li $t1, 1
  add $t2, $t0, $t1
  sw $t2, t6
  lw $t0, t6
  sw $t0, global_i
  j L_while_1
L_end_2:
  lw $t0, global_sum
  sw $t0, global_item_a
  lw $t0, global_item_a
  li $t1, 20
  slt $t2, $t0, $t1
  sw $t2, t7
  lw $t0, t7
  beq $t0, $zero, L_else_3
  lw $a0, global_item_a
  li $v0, 1
  syscall
  la $a0, __newline
  li $v0, 4
  syscall
  j L_end_4
L_else_3:
  li $a0, 0
  li $v0, 1
  syscall
  la $a0, __newline
  li $v0, 4
  syscall
L_end_4:
  li $v0, 10
  syscall

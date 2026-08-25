j <reset_vector>
li ra,0
li sp,0
li gp,0
li tp,0
li t0,0
li t1,0
li t2,0
li s0,0
li s1,0
li a0,0
li a1,0
li a2,0
li a3,0
li a4,0
li a5,0
li a6,0
li a7,0
li s2,0
li s3,0
li s4,0
li s5,0
li s6,0
li s7,0
li s8,0
li s9,0
li s10,0
li s11,0
li t3,0
li t4,0
li t5,0
li t6,0
li gp,0
li a0,1
slli a0,a0,0x1f
bltz a0,<reset_vector+0x9c>
nop 
li gp,1
li a7,93
li a0,0
addi sp,sp,-32
auipc t0,0x8
addi t0,t0,-164
auipc t1,0x8
lw t1,-132(t1)
li t2,0
li t3,0
bge t2,t1,<loop_end>
slli t4,t2,0x2
add t4,t4,t0
lw t5,0(t4)
add t3,t3,t5
addi t2,t2,1
j <loop>
mv a0,t3
hcf
nop 
nop 
nop 
nop 
nop 
hcf

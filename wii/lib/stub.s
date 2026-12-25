# Lives at 0x80001800 while a game runs, in the place of the Homebrew Channel's own loader.
# exit(), HOME and a crash all jump here: it copies a program from memory and starts it.
	.set r0,0; .set r3,3; .set r4,4; .set r5,5; .set r6,6; .set r7,7; .set r8,8; .set r9,9; .set r10,10; .set r11,11; .set r12,12
	.section .text
	.globl _start
_start:
	b go
	.ascii "STUBHAXX"        # what the C library looks for before it jumps here
source:
	.long 0                  # the program to start now
next:
	.long 0                  # the one to start the time after
go:
	mfmsr r3
	rlwinm r3,r3,0,17,15     # no interrupts
	mtmsr r3
	isync
	bl here
here:
	mflr r12
	lwz r10,source-here(r12)
	lwz r9,next-here(r12)
	stw r9,source-here(r12)
	addi r9,r12,source-here
	dcbst 0,r9
	sync
	li r11,0                 # section number * 4
section:
	add r9,r10,r11
	lwz r7,0x90(r9)          # size
	cmpwi r7,0
	beq skip
	lwz r5,0(r9)             # place in the file
	add r5,r5,r10
	lwz r6,0x48(r9)          # address
	addi r7,r7,31
	srwi r7,r7,5
	mtctr r7
copy:                        # 32 bytes at a time
	lwz r0,0(r5);  stw r0,0(r6)
	lwz r0,4(r5);  stw r0,4(r6)
	lwz r0,8(r5);  stw r0,8(r6)
	lwz r0,12(r5); stw r0,12(r6)
	lwz r0,16(r5); stw r0,16(r6)
	lwz r0,20(r5); stw r0,20(r6)
	lwz r0,24(r5); stw r0,24(r6)
	lwz r0,28(r5); stw r0,28(r6)
	dcbst 0,r6
	sync
	icbi 0,r6
	addi r5,r5,32
	addi r6,r6,32
	bdnz copy
skip:
	addi r11,r11,4
	cmpwi r11,72
	blt section
	sync
	isync
	lwz r9,0xE0(r10)
	mtctr r9
	bctr

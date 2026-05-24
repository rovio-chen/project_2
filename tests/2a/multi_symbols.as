A	lw	0	1	d1
B	sw	0	1	d2
	beq	0	0	A
	lw	0	2	Undef1
	lw	0	2	Undef2
	halt
d1	.fill	1
d2	.fill	2
C	.fill	A
D	.fill	Undef1

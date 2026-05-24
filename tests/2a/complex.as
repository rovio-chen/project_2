Main	lw	0	1	val
	nor	1	2	3
	add	3	4	5
	sw	1	2	Extern
	beq	0	0	Main
	jalr	5	6
	noop
	halt
val	.fill	42
Ptr	.fill	Main
locPtr	.fill	val

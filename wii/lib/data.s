	.section .rodata
	.globl stub_bin, stub_bin_end
	.balign 32
stub_bin:
	.incbin "stub.bin"
stub_bin_end:
	.section .data.letters,"aw"
	.globl lettres_jeu_bin
	.balign 32
lettres_jeu_bin:
	.incbin "lettres_jeu.bin"
	.balign 32

	.section .rodata
	.globl stub_bin, stub_bin_end
	.balign 32
stub_bin:
	.incbin "stub.bin"
stub_bin_end:
	.section .data.letters,"aw"
	.globl letters_game_bin
	.balign 32
letters_game_bin:
	.incbin "letters_game.bin"
	.balign 32

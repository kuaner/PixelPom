.section .rodata.pixel_scenes,"a",@progbits
.balign 4
.global _binary_scenes_bin_start
_binary_scenes_bin_start:
.incbin "src/scenes.bin"

# Needs ltk and nasm. "make run" also needs DOSBox-X.
synth.com: synth.asm gen.ltk ../c64/silhouette.txt
	ltk gen.ltk .
	nasm -f bin synth.asm -o $@

run: synth.com
	dosbox-x -conf dosbox-x.conf

.PHONY: run

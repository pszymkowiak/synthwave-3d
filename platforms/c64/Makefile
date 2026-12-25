# Needs ltk and 64tass. "make run" also needs VICE.
synthwave.prg: synthwave.asm gen.ltk silhouette.txt
	ltk gen.ltk . 56 28
	64tass -q synthwave.asm -o $@

run: synthwave.prg
	x64sc -autostart synthwave.prg

.PHONY: run

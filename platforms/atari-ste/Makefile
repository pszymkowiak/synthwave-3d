# Needs ltk and vasm (68000, Motorola syntax). "make run" also needs Hatari.
VASM ?= vasmm68k_mot

SYNTH.PRG: synth.s gen.ltk ../c64/silhouette.txt
	ltk gen.ltk .
	$(VASM) -quiet -Ftos -m68000 -o $@ synth.s

run: SYNTH.PRG
	hatari --machine ste --memsize 1 SYNTH.PRG

.PHONY: run

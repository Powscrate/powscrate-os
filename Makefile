# Powscrate OS — commandes principales
.PHONY: all desktop demo kernel image run web clean iso check boot-test test data-disk live

all: desktop

desktop:
	$(MAKE) -C desktop

demo: desktop
	POWSCRATE_DEMO=1 POWSCRATE_SHOT=/tmp/shot desktop/powscrate-desktop
	python3 tools/ppm2png.py /tmp/shot

kernel:
	./os/build-kernel.sh

image:
	./os/build-image.sh

# Séquentiel, même si l'appelant utilise make -j.
live:
	$(MAKE) test
	$(MAKE) image
	$(MAKE) check
	$(MAKE) iso
	sha256sum os/powscrate-os.iso

data-disk:
	sh tools/create-data-disk.sh

iso:
	./os/build-iso.sh

test:
	$(MAKE) -C desktop font-data.h
	$(CC) -O1 -g -fsanitize=address,undefined -o /tmp/powscrate-test-presentation tests/test-presentation.c -lm
	/tmp/powscrate-test-presentation

check:
	python3 tools/check-image.py

boot-test:
	$(MAKE) -C desktop font-data.h
	python3 tools/boot-test.py

run:
	./os/run-qemu.sh

web:
	python3 -m http.server 8000 --bind 0.0.0.0 -d web

clean:
	$(MAKE) -C desktop clean
	rm -rf os/rootfs-build os/initramfs.cpio.gz os/bzImage desktop/*.ppm os/iso-root os/powscrate-os.iso os/test-results

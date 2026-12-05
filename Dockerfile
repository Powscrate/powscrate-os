# Powscrate OS — environnement de build reproductible
#   docker build -t powscrate-os .
#   docker run --rm -it powscrate-os        (compile tout + lance QEMU)
FROM debian:bookworm-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential flex bison bc libssl-dev libelf-dev \
    git busybox-static cpio gzip qemu-system-x86 \
    grub-pc-bin grub-efi-amd64-bin grub-common xorriso mtools \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /powscrate
COPY . /powscrate

RUN make kernel image check iso

CMD ["make", "run"]

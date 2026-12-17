#!/bin/bash
# Build Squeezelite-ESP32 for the RaspiAudio Muse Radio (ESP32-S3) in Docker.
# Output: build-s3/ (recovery.bin, squeezelite.bin, bootloader, partition table)
#         build-s3/museradio-full.bin  (single image to flash at 0x0)
set -e
cd "$(dirname "$0")"
IMAGE=squeezelite-museradio-idf:4.4.7
docker image inspect $IMAGE >/dev/null 2>&1 || docker build -t $IMAGE docker/muse-radio
# start the configuration again when the defaults changed: kconfig keeps old values otherwise
if [ -f sdkconfig.museradio ] && [ -n "$(find sdkconfig.defaults build-scripts/MuseRadio-S3-sdkconfig.defaults main/Kconfig.projbuild -newer sdkconfig.museradio)" ]; then
  echo "Defaults changed: regenerating sdkconfig.museradio"
  rm -rf sdkconfig.museradio build-s3
fi
# idf.py takes the target from the defaults files, so drop the base file's esp32 target
{ grep -v '^CONFIG_IDF_TARGET' sdkconfig.defaults; cat build-scripts/MuseRadio-S3-sdkconfig.defaults; } > sdkconfig.museradio.defaults
docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD":/project -w /project $IMAGE bash -c "
  set -e
  git config --global --add safe.directory '*'
  # cmake directly: idf.py would guess the esp32 target from the repo's own sdkconfig
  [ -f build-s3/CMakeCache.txt ] || cmake -G Ninja -B build-s3 -DIDF_TARGET=esp32s3 -DSDKCONFIG=sdkconfig.museradio -DSDKCONFIG_DEFAULTS=sdkconfig.museradio.defaults -DPYTHON_DEPS_CHECKED=1 -DESP_PLATFORM=1 .
  ninja -C build-s3 all
  # OTA data that selects ota_0 (Squeezelite): the empty default would boot the recovery app
  python -c \"import struct,binascii; seq=1; e=struct.pack('<I',seq)+b'\\xff'*24+struct.pack('<I',binascii.crc32(struct.pack('<I',seq),0xFFFFFFFF)&0xFFFFFFFF); open('build-s3/ota_data_initial.bin','wb').write(e+b'\\xff'*(0x2000-len(e)))\"
  cd build-s3 && esptool.py --chip esp32s3 merge_bin -o museradio-full.bin \$(head -1 flash_args) \$(tail -n +2 flash_args | tr '\n' ' ')
"

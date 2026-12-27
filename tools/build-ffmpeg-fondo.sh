#!/usr/bin/env bash
# FFmpeg solo de audio para fondo360.xex (client/fondo): sin vídeo, sin red, sin hilos y sin AltiVec, para que el
# módulo residente ocupe poco. Uso: tools/build-ffmpeg-fondo.sh [xbox|pc]. Mismas fuentes que build-ffmpeg-x360.sh.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
target=${1:-xbox}
version=7.1.5
digest=de668509caf9e35e3cd162473441fdb29538c6d96ed080292b3cf9e6fc5d558f
work="$root/.work"; archive="$work/src/ffmpeg-$version.tar.xz"; out="$work/ffmpeg-fondo-$target"
stamp="v1 $(sha256sum "$0" | cut -c1-16)"
[[ -f "$out/.stamp" && $(cat "$out/.stamp") == "$stamp" ]] && exit 0
mkdir -p "$work/src"
[[ -f "$archive" ]] || { curl -fL --retry 2 "https://ffmpeg.org/releases/ffmpeg-$version.tar.xz" -o "$archive.part"; mv "$archive.part" "$archive"; }
echo "$digest  $archive" | sha256sum -c - >/dev/null
build="$work/build-fondo-$target"; rm -rf "$build" "$out"; mkdir -p "$build/src"
tar -C "$build/src" --strip-components=1 -xf "$archive"
# Transformadas de más de 8192 puntos: ningún formato de música las usa y sus tablas ocuparían 18 MB residentes.
sed -i -E '/SR_TABLE\((16384|32768|65536|131072|262144|524288|1048576|2097152)\)/d; /^DECL_SR_CODELET\((16384|32768|65536|131072|262144|524288|1048576|2097152),/d; /ff_tx_fft(16384|32768|65536|131072|262144|524288|1048576|2097152)_ns_def\)/d' "$build/src/libavutil/tx_template.c"
flags=(--extra-cflags="-ffunction-sections -fdata-sections")
if [[ $target == xbox ]]; then
    prefix="${XSDK_TOOLCHAIN:-$HOME/xsdk-gcc}/bin/powerpc-xsdk-elf-"
    # -fdisable-rtl-combine: el mismo cuidado que build-ffmpeg-x360.sh con las comparaciones int64 (xsdk-gcc).
    flags=(--enable-cross-compile --target-os=none --arch=ppc --cpu=generic --cross-prefix="$prefix"
        --disable-altivec --disable-vsx --disable-power8 --disable-pic
        --extra-cflags="-mcpu=cell -mtune=cell -mno-altivec -fno-pic -fno-tree-vectorize -fdisable-rtl-combine -ffunction-sections -fdata-sections -I${XSDK_DIR:?}/include"
        --extra-ldflags="-static -nostdlib -T $XSDK_DIR/src/xsdk.ld"
        --extra-libs="-Wl,--start-group $XSDK_DIR/build/libxsdk.a -lc -lm -lgcc -Wl,--end-group")
fi
cd "$build"
src/configure --prefix="$out" --disable-autodetect --disable-everything --enable-static --disable-shared \
    --disable-gpl --disable-version3 --disable-nonfree --disable-network --disable-programs --disable-doc --disable-debug \
    --disable-avdevice --disable-avfilter --disable-swscale --disable-postproc --disable-pthreads --disable-x86asm --enable-small \
    --enable-decoder=aac,mp3float,flac,vorbis,opus,pcm_s16le,pcm_s24le,pcm_s32le,pcm_f32le,pcm_u8 \
    --enable-parser=aac,opus,mpegaudio,flac,vorbis --enable-demuxer=matroska,mp3,flac,ogg,wav,aac "${flags[@]}" > configure.txt
for f in AAC_DECODER MP3FLOAT_DECODER FLAC_DECODER VORBIS_DECODER OPUS_DECODER MP3_DEMUXER FLAC_DEMUXER OGG_DEMUXER WAV_DEMUXER; do
    grep -qx "#define CONFIG_$f 1" config_components.h || { echo "falta $f" >&2; exit 1; }
done
# --enable-small compila todo para ocupar poco; el FLAC de 24 bits es lo que más trabajo da y va compilado para correr.
echo 'libavcodec/flacdec.o libavcodec/flacdsp.o libavcodec/flac_parser.o libavutil/crc.o: CFLAGS += -O3' >> ffbuild/config.mak
make -j"${JOBS:-8}" install > make.txt 2>&1 || { tail -20 make.txt; exit 1; }
echo "$stamp" > "$out/.stamp"
du -ch "$out"/lib/*.a | tail -1

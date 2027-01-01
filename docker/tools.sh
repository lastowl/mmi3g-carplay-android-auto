# the SH4 compiler, unpacked once into /tool
mkdir -p /tool /o; [ -d /tool/usr/bin ] || for d in /w/third_party/debs/*.deb; do dpkg-deb -x $d /tool; done
export PATH=/tool/usr/bin:$PATH LD_LIBRARY_PATH=$(ls -d /tool/usr/lib/*-linux-gnu | head -1)
B=/w/third_party/sdk-build; export MMI_SYSROOT=$B/sysroot MMI_CC=sh4-linux-gnu-gcc; G="sh $B/sdk/shle-nto-gcc"

# OpenSSL 3.5 for the MMI as one library, build/libmmi-tlscrypto.so, with only the functions our program uses (openssl-names.py).
# Run by build.sh. Needs third_party/openssl/openssl-3.5.10.tar.gz, the original release. Kept in its own volume, so slow only once.
set -u
. /w/docker/tools.sh
D=/o/ssl; mkdir -p $D; cd $D; printf '#!/bin/sh\nexec sh %s/sdk/shle-nto-gcc "$@"\n' $B > cc; chmod +x cc
T=/w/third_party/openssl/openssl-3.5.10.tar.gz
echo "809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03  $T" | sha256sum -c --quiet || exit 1
[ -d openssl-3.5.10 ] || tar xf $T; cd openssl-3.5.10
cat > Configurations/90-mmi.conf <<'C'
my %targets=( "mmi-qnx-sh4" => { inherit_from=>["BASE_unix"], template=>0, CC=>"/o/ssl/cc", CFLAGS=>"-O2 -std=gnu99 -fPIC -ffunction-sections -fdata-sections", bn_ops=>"BN_LLONG", thread_scheme=>"pthreads", lib_cppflags=>"-D_QNX_SOURCE -DNO_SYSLOG -DOPENSSL_DEV_NO_ATOMICS", cflags=>"-fPIC", ex_libs=>"-lsocket", dso_scheme=>"dlfcn", shared_target=>"linux-shared", AR=>"sh4-linux-gnu-ar", RANLIB=>"sh4-linux-gnu-ranlib" } );
C
if [ ! -f libssl.a ]; then
  perl Configure mmi-qnx-sh4 no-shared no-asm no-sock no-http no-tests no-apps no-docs no-engine no-legacy no-module no-dso no-async no-ui-console no-quic no-ml-kem no-ml-dsa no-slh-dsa no-comp no-srp no-cms no-ts no-ocsp no-ct no-sm2 no-sm3 no-sm4 no-idea no-seed no-camellia no-aria no-whirlpool no-gost no-dtls no-secure-memory --with-rand-seed=devrandom > conf.log 2>&1 || { tail -15 conf.log; exit 1; }
  make -j5 build_libs > make.log 2>&1 || { grep -E 'error|Error' make.log | head; exit 1; }
fi
X=sh4-linux-gnu-; N=$D/names; ${X}nm --defined-only libssl.a libcrypto.a 2> /dev/null | python3 -I /w/docker/openssl-names.py > $N; [ $(wc -l < $N) -gt 60 ] || exit 1
{ echo "{global:"; sed 's/$/;/' $N; echo "local:*;};"; } > $D/map
# this processor has no 64-bit atomics; no start code (-z text refuses what would have to be changed while loading)
$G -c -O2 -std=gnu99 -fPIC -Wall /w/src/helpers/atomic64.c -o $D/atomic64.o || exit 1
${X}ld -EL -shared -o $D/new.so $(sed 's/^/-u /' $N) --gc-sections --version-script=$D/map -soname libmmi-tlscrypto.so --hash-style=sysv --build-id=none -z norelro -z now -z max-page-size=0x1000 -z noexecstack -z text \
  $D/atomic64.o --start-group libssl.a libcrypto.a $($MMI_CC -m4a -ml -print-libgcc-file-name) --end-group -L$MMI_SYSROOT/usr/lib -lc || exit 1
python3 -I $B/sdk/qnx-elf-fix.py $D/new.so && ${X}strip --strip-unneeded -o /w/build/libmmi-tlscrypto.so $D/new.so && echo "OPENSSL_OK functions=$(wc -l < $N)"

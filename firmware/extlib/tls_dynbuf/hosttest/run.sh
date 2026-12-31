#!/bin/sh
# PC test of tls_dynbuf against a local Python TLS 1.2 server (no internet server).
# Needs: gcc (MinGW), git, openssl, python 3. Work files go to $WORK (default ./work, gitignored by .gitignore here).
# mbedTLS source: espressif/mbedtls 2b8e772fc1 (= ESP-IDF v4.4.7 submodule, mbedTLS 2.28.7).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=${WORK:-$HERE/work}
PORT=${PORT:-4433}
mkdir -p "$WORK/obj" "$WORK/certs"
cd "$WORK"
if [ ! -d mbedtls ]; then
  git clone -q --filter=blob:none --no-checkout https://github.com/espressif/mbedtls.git mbedtls
  git -C mbedtls checkout -q 2b8e772fc1cb0732cda3bae7d1e9d6f4cfaf63d9
fi
# default config + platform memory hooks; time/date and net sockets off (as on the device / not needed)
sed -e 's#^//\#define MBEDTLS_PLATFORM_MEMORY#\#define MBEDTLS_PLATFORM_MEMORY#' \
    -e 's#^\#define MBEDTLS_HAVE_TIME_DATE#//\#define MBEDTLS_HAVE_TIME_DATE#' \
    -e 's#^\#define MBEDTLS_NET_C#//\#define MBEDTLS_NET_C#' mbedtls/include/mbedtls/config.h > cfg.h
I="-Imbedtls/include -I. -DMBEDTLS_CONFIG_FILE=<cfg.h>"
for f in mbedtls/library/*.c; do o=obj/$(basename $f .c).o; [ -f $o ] || gcc -O1 $I -c $f -o $o; done
rm -f libmbed.a; ar rcs libmbed.a obj/*.o
W=""; for f in setup free session_reset set_bio read write send_alert_message close_notify handshake_client_step; do W="$W -Wl,--wrap=mbedtls_ssl_$f"; done
gcc -O1 -Wall -Wextra $I -include "$HERE/testhook.h" -c "$HERE/../src/aq_tls_dynbuf.c" -o dyn.o
gcc -O1 $I "$HERE/client.c" dyn.o libmbed.a $W -lws2_32 -ladvapi32 -o client_dyn.exe
gcc -O1 $I "$HERE/client.c" libmbed.a -lws2_32 -ladvapi32 -o client_plain.exe
# throwaway test PKI: root (trusted by the client) -> intermediate -> leaf "localhost"; "other" = wrong CA
cd certs
export MSYS_NO_PATHCONV=1
openssl req -x509 -newkey rsa:4096 -nodes -keyout root.key -out root.pem -days 30 -subj "/CN=AQ Test Root" -addext "basicConstraints=critical,CA:TRUE" -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
openssl req -newkey rsa:2048 -nodes -keyout int.key -out int.csr -subj "/CN=AQ Test Intermediate" 2>/dev/null
printf "basicConstraints=critical,CA:TRUE\nkeyUsage=critical,keyCertSign,cRLSign\n" > int.ext
openssl x509 -req -in int.csr -CA root.pem -CAkey root.key -CAcreateserial -out int.pem -days 30 -extfile int.ext 2>/dev/null
openssl req -newkey rsa:2048 -nodes -keyout leaf.key -out leaf.csr -subj "/CN=localhost" 2>/dev/null
printf "subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\n" > leaf.ext
openssl x509 -req -in leaf.csr -CA int.pem -CAkey int.key -CAcreateserial -out leaf.pem -days 30 -extfile leaf.ext 2>/dev/null
cat leaf.pem int.pem > chain.pem
openssl req -x509 -newkey rsa:2048 -nodes -keyout other.key -out other.pem -days 30 -subj "/CN=Other Root" 2>/dev/null
cd ..
cp "$HERE/server.py" .
python server.py $PORT & SP=$!
sleep 2
echo "== without tls_dynbuf (first lines)"; ./client_plain.exe $PORT | head -2
echo "== with tls_dynbuf"; ./client_dyn.exe $PORT; R=$?
kill $SP
exit $R

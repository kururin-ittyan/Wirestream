#!/bin/sh
# Wirestream host tests: register-mock tests + compile-failure expectations.
set -u
cd "$(dirname "$0")"
CXX="${CXX:-g++}"
FLAGS="-std=c++11 -Wall -Wextra -Werror"
if [ "${WIRESTREAM_SANITIZE:-0}" = "1" ]; then
  FLAGS="$FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer"
  echo "== AddressSanitizer + UndefinedBehaviorSanitizer =="
fi

echo "== host_test =="
$CXX $FLAGS -o /tmp/wirestream_host_test host_test.cpp || exit 1
/tmp/wirestream_host_test || exit 1

echo "== megaavr_host_test =="
$CXX $FLAGS -o /tmp/wirestream_megaavr_host_test megaavr_host_test.cpp || exit 1
/tmp/wirestream_megaavr_host_test || exit 1

echo "== rp2040_host_test =="
$CXX $FLAGS -o /tmp/wirestream_rp2040_host_test rp2040_host_test.cpp || exit 1
/tmp/wirestream_rp2040_host_test || exit 1

echo "== esp32_host_test =="
$CXX $FLAGS -o /tmp/wirestream_esp32_host_test esp32_host_test.cpp || exit 1
/tmp/wirestream_esp32_host_test || exit 1

echo "== renesas_host_test =="
$CXX $FLAGS -o /tmp/wirestream_renesas_host_test renesas_host_test.cpp || exit 1
/tmp/wirestream_renesas_host_test || exit 1

echo "== compile-failure expectations =="
fail=0
for f in fail/*.cpp; do
  if $CXX $FLAGS -fsyntax-only "$f" 2>/dev/null; then
    echo "FAIL: $f compiled but should not"
    fail=1
  else
    echo "ok (rejected): $f"
  fi
done
exit $fail

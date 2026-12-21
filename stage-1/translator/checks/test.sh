set -euo pipefail
./check-decoder | diff -u "$(dirname "$0")/decoder-expected.txt" -
echo "PASS: 11 decoder cases"
reject() {
    local output code=0 pattern=$1
    shift
    output=$(timeout 2 ./translate "$@" 2>&1) || code=$?
    [[ $code == 1 && $output == "$pattern"* ]] || {
        echo "Unexpected result for $*: $code $output"; exit 1;
    }
}
reject Usage
reject if_nametoindex ct_missing0
reject Usage ct_missing0 --wrong
reject Usage vcan0 --toyota-example extra
echo "PASS: 4 command-line errors"

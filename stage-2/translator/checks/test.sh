set -euo pipefail

./check-decoder | diff -u checks/expected.txt -
echo "PASS: 11 decoder cases"

reject() {
    local output code=0 pattern=$1
    shift
    output=$(timeout 2 ./translate "$@" 2>&1) || code=$?
    [[ $code == 1 && $output == "$pattern"* ]] || {
        echo "Unexpected result for $*: $code $output"
        exit 1
    }
}

reject Usage
reject if_nametoindex ct_missing0
reject Usage ct_missing0 --wrong
reject Usage vcan0 --toyota-example extra
reject Usage ct_missing0 --save 128
reject Usage ct_missing0 --save 0 file.bin
reject Usage ct_missing0 --save 129 file.bin

echo "PASS: 7 command-line checks"

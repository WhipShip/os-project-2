set -euo pipefail

# The decoder and original command-line checks run from Stage 1 (see Makefile).
reject() {
    local output code=0 pattern=$1
    shift
    output=$(timeout 2 ./translate "$@" 2>&1) || code=$?
    [[ $code == 1 && $output == "$pattern"* ]] || {
        echo "Unexpected result for $*: $code $output"
        exit 1
    }
}

reject Usage ct_missing0 --save 128
reject Usage ct_missing0 --save 0 file.bin
reject Usage ct_missing0 --save 129 file.bin

echo "PASS: 3 --save command-line checks"

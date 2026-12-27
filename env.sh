# Source from anywhere inside this repository (not from inside una-sdk/).
ROOT="$(git rev-parse --show-toplevel)"
export UNA_SDK="${UNA_SDK:-$ROOT/una-sdk}"
export PATH="$(echo "$ROOT"/tools/arm-gnu-toolchain-*/bin):$ROOT/tools/venv/bin:$PATH"

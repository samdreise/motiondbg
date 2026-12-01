#!/usr/bin/env bash

set -eou pipefail
cd "$(dirname "$0")" 

cmake --workflow --preset dev
./build/dev/motiondbg




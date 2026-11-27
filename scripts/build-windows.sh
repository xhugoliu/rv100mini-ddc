#!/bin/zsh
set -euo pipefail

project_dir="${0:A:h:h}"
output_dir="${project_dir}/.build/windows"
zig_executable="${DDC_ZIG:-zig}"
binary_name="RV100miniHotkey.exe"

mkdir -p "${output_dir}"
scratch_dir="$(mktemp -d "${output_dir}/.compile.XXXXXX")"
trap 'rm -rf -- "${scratch_dir}"' EXIT

# A 32-bit Windows build also runs on x64 and Windows on Arm.
"${zig_executable}" cc -target x86-windows-gnu -DUNICODE -D_UNICODE \
  -Wall -Wextra -Werror -Os -s -municode -Wl,--subsystem,windows \
  "${project_dir}/Sources/WindowsHotkey/main.c" \
  -ldxva2 -luser32 -lshell32 -ladvapi32 \
  -o "${scratch_dir}/${binary_name}"

mv -f -- "${scratch_dir}/${binary_name}" "${output_dir}/${binary_name}"
printf '%s\n' "${output_dir}/${binary_name}"

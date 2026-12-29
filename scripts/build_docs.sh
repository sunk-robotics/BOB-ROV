#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

documentation_environment="$PWD/.cache/docs-venv"
if [[ ! -x "$documentation_environment/bin/rosdoc2" ||
      ! -x "$documentation_environment/bin/sphinx-build" ]] ||
   ! "$documentation_environment/bin/python" -c 'import shibuya' 2>/dev/null; then
  printf 'The workspace documentation environment needs rosdoc2, Sphinx, and Shibuya.\n' >&2
  printf 'From the workspace root in the ros-jazzy Distrobox, run:\n' >&2
  printf '  /usr/bin/python3 -m venv .cache/docs-venv\n' >&2
  printf '  .cache/docs-venv/bin/python -m pip install -r docs/requirements.txt\n' >&2
  exit 1
fi

# rosdoc2 starts sphinx-build through PATH.
export PATH="$documentation_environment/bin:$PATH"

shopt -s nullglob
package_manifests=()
for package_manifest in src/*/package.xml; do
  package_directory="${package_manifest%/package.xml}"
  if [[ ! -f "docs/vendor/${package_directory##*/}/package.xml" ]]; then
    package_manifests+=("$package_manifest")
  fi
done
package_manifests+=(docs/vendor/*/package.xml)
if (( ${#package_manifests[@]} == 0 )); then
  printf 'No package manifests found for documentation.\n' >&2
  exit 1
fi

# Build API owners before guides that refer to their symbols. The Sphinx link
# extension reads the tag files emitted by each package's Doxygen builder.
api_package_order=(spi i2c control sensors arm comms)
ordered_manifests=()
for package_name in "${api_package_order[@]}"; do
  if [[ -f "src/$package_name/package.xml" ]]; then
    ordered_manifests+=("src/$package_name/package.xml")
  fi
done
for package_manifest in "${package_manifests[@]}"; do
  package_directory="${package_manifest%/package.xml}"
  package_name="${package_directory##*/}"
  if [[ ! " ${api_package_order[*]} " == *" $package_name "* ]]; then
    ordered_manifests+=("$package_manifest")
  fi
done

failed_packages=()
for package_manifest in "${ordered_manifests[@]}"; do
  package_directory="${package_manifest%/package.xml}"
  printf '\nBuilding documentation for %s\n' "$package_directory"
  if ! rosdoc2 build --package-path "$package_directory"; then
    failed_packages+=("$package_directory")
  fi
done

if (( ${#failed_packages[@]} > 0 )); then
  printf '\nDocumentation build failed for:\n' >&2
  printf '  %s\n' "${failed_packages[@]}" >&2
  exit 1
fi

printf '\nBuilding the workspace documentation homepage\n'
sphinx-build -E -W -d docs_build/workspace/doctrees docs/workspace docs_output

printf '\nBuilt documentation for %s packages. Open docs_output/index.html.\n' "${#package_manifests[@]}"

#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
IMAGE="imageviewer-linux-builder:latest"

HOST_ROOT="$ROOT"
HOST_DOCKER_DIR="$ROOT/docker"
HOST_DOCKERFILE="$ROOT/docker/Dockerfile.linux"

case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*)
    if command -v cygpath >/dev/null 2>&1; then
      HOST_ROOT="$(cygpath -w "$ROOT")"
      HOST_DOCKER_DIR="$(cygpath -w "$ROOT/docker")"
      HOST_DOCKERFILE="$(cygpath -w "$ROOT/docker/Dockerfile.linux")"
    fi
    ;;
esac

ARCH="both"
PACKAGE=1
NO_USER=0

usage() {
  cat <<'EOF'
Usage: ./docker/build_linux.sh [options]

Build ImageViewer Linux packages with Docker:
  amd64  native build in an amd64 container
  arm64  cross-compile in the same amd64 container

Options:
  --arch amd64|arm64|both   Target architecture (default: both)
  --no-package              Build only; skip package_ImageViewApp_portable
  --no-user                 Do not pass --user to docker run (Windows /mnt/d)
  -h, --help                Show this help

Outputs:
  build-docker-amd64/dist/ImageViewer-<version>-linux-x64-portable.tar.gz
  build-docker-arm64/dist/ImageViewer-<version>-linux-arm64-portable.tar.gz
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --arch)
      [ $# -ge 2 ] || { echo "missing value for --arch" >&2; exit 2; }
      ARCH="$2"
      shift 2
      ;;
    --arch=*)
      ARCH="${1#*=}"
      shift
      ;;
    --no-package)
      PACKAGE=0
      shift
      ;;
    --no-user)
      NO_USER=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "unknown option: $1" >&2
      usage >&2
      exit 2
      ;;
  esac
done

case "$ARCH" in
  amd64|arm64|both) ;;
  *)
    echo "invalid --arch: $ARCH" >&2
    exit 2
    ;;
esac

command -v docker >/dev/null 2>&1 || {
  echo "error: docker not found" >&2
  exit 1
}

docker info >/dev/null 2>&1 || {
  echo "error: docker daemon is not running or not accessible" >&2
  exit 1
}

if git -C "$ROOT" rev-parse --git-dir >/dev/null 2>&1; then
  if [ -n "$(git -C "$ROOT" submodule status --recursive 2>/dev/null | grep '^-' || true)" ]; then
    echo "error: uninitialized submodules detected" >&2
    echo "run: git submodule update --init --recursive" >&2
    exit 1
  fi
fi

DOCKER_USER_ARGS=()
if [ "$(uname -s)" = "Linux" ] && [ "$NO_USER" -eq 0 ]; then
  DOCKER_USER_ARGS=(--user "$(id -u):$(id -g)" -e HOME=/tmp)
fi

run_build() {
  local name="$1"
  local build_dir="$2"
  local toolchain="${3:-}"
  local -a cmake_args=(
    -G "Unix Makefiles"
    -DCMAKE_BUILD_TYPE=Release
    -DWITH_GIFLIB=ON
    -DWITH_LIBWEBP=ON
    -DWITH_LIBHEIF=ON
    -DWITH_LIBRAW=ON
  )
  local cmd="cmake -S . -B '$build_dir'"
  local arg

  for arg in "${cmake_args[@]}"; do
    cmd+=" '$arg'"
  done
  if [ -n "$toolchain" ]; then
    cmd+=" -DCMAKE_TOOLCHAIN_FILE='$toolchain'"
  fi
  cmd+="; cmake --build '$build_dir' --parallel \"\$(nproc)\""
  if [ "$PACKAGE" -eq 1 ]; then
    cmd+="; cmake --build '$build_dir' --target package_ImageViewApp_portable"
  fi

  echo "==> building $name"
  MSYS_NO_PATHCONV=1 docker run --rm --platform linux/amd64 \
    ${DOCKER_USER_ARGS[@]+"${DOCKER_USER_ARGS[@]}"} \
    -v "$HOST_ROOT:/src" -w /src \
    "$IMAGE" \
    bash -c "$cmd"
}

echo "==> building builder image"
MSYS_NO_PATHCONV=1 docker build --platform linux/amd64 \
  -f "$HOST_DOCKERFILE" \
  -t "$IMAGE" \
  "$HOST_DOCKER_DIR"

if [ "$ARCH" = "both" ] || [ "$ARCH" = "amd64" ]; then
  run_build "linux-x64" "build-docker-amd64"
fi

if [ "$ARCH" = "both" ] || [ "$ARCH" = "arm64" ]; then
  run_build "linux-arm64" "build-docker-arm64" "cmake/aarch64-linux-gnu.cmake"
fi

if [ "$PACKAGE" -eq 1 ]; then
  # Archive names carry the version (see ImageViewApp/app/version.h), so glob
  # instead of hard-coding a release number here.
  shopt -s nullglob
  for file in "$ROOT"/build-docker-*/dist/ImageViewer-*.tar.gz; do
    echo "package: $file"
  done
  shopt -u nullglob
fi

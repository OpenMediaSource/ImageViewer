#!/usr/bin/env bash
# Cross-compile ImageViewer macOS packages with osxcross inside Docker.
#
# The Apple SDK is not redistributable, so it is supplied by the caller (see
# docker/README.md). Everything else (osxcross, rcodesign, toolchain) comes from
# docker/Dockerfile.macos.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
IMAGE="imageviewer-macos-builder:latest"
SDK_DIR="$ROOT/docker/sdk"
DOCKERFILE="$ROOT/docker/Dockerfile.macos"

# Pinned community SDK used by --download-sdk (macOS 15.5, ~75 MB). Unofficial
# redistribution; review the license before using it. Any other MacOSX*.sdk
# archive in docker/sdk/ works too.
SDK_URL="${IMAGEVIEWER_MACOS_SDK_URL:-https://github.com/joseluisq/macosx-sdks/releases/download/15.5/MacOSX15.5.sdk.tar.xz}"
SDK_URL_SHA256="${IMAGEVIEWER_MACOS_SDK_SHA256:-c15cf0f3f17d714d1aa5a642da8e118db53d79429eb015771ba816aa7c6c1cbd}"
SDK_FILE="${IMAGEVIEWER_MACOS_SDK_FILE:-MacOSX15.5.sdk.tar.xz}"

HOST_ROOT="$ROOT"
HOST_DOCKER_DIR="$ROOT/docker"
HOST_SDK_DIR="$SDK_DIR"
HOST_DOCKERFILE="$DOCKERFILE"

case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*)
    if command -v cygpath >/dev/null 2>&1; then
      HOST_ROOT="$(cygpath -w "$ROOT")"
      HOST_DOCKER_DIR="$(cygpath -w "$ROOT/docker")"
      HOST_SDK_DIR="$(cygpath -w "$SDK_DIR")"
      HOST_DOCKERFILE="$(cygpath -w "$DOCKERFILE")"
    fi
    ;;
esac

ARCH="both"
PACKAGE=1
NO_USER=0
REBUILD_IMAGE=0
DOWNLOAD_SDK=0
JOBS=6
SDK_PATH=""

usage() {
  cat <<'EOF'
Usage: ./docker/build_macos.sh [options]

Build ImageViewer macOS packages by cross-compiling with osxcross in Docker.
The Apple SDK must be placed in docker/sdk/ (or downloaded with --download-sdk).

Options:
  --arch arm64|x64|both     Target architecture (default: both)
  --sdk PATH                Use this MacOSX*.sdk.tar.{xz,bz2,gz} archive
  --download-sdk            Download the pinned community SDK into docker/sdk/
  --no-package              Build only; skip package_ImageViewApp_portable
  --rebuild-image           Rebuild the builder image even if it exists
  --image TAG               Builder image tag (default: imageviewer-macos-builder:latest)
  --jobs N                  Parallel jobs for the osxcross image build (default: 6)
  --no-user                 Do not pass --user to docker run (Windows /mnt/d)
  -h, --help                Show this help

Outputs:
  build-docker-macos-arm64/dist/ImageViewer-<version>-macos-arm64-portable.zip
  build-docker-macos-x64/dist/ImageViewer-<version>-macos-x64-portable.zip

Notes:
  - macOS packages are ad-hoc signed with rcodesign inside the image; without a
    Developer ID they are not notarized and Gatekeeper asks for confirmation.
  - macOS tests cannot run on Linux; only compilation and packaging are checked.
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
    --sdk)
      [ $# -ge 2 ] || { echo "missing value for --sdk" >&2; exit 2; }
      SDK_PATH="$2"
      shift 2
      ;;
    --sdk=*)
      SDK_PATH="${1#*=}"
      shift
      ;;
    --download-sdk)
      DOWNLOAD_SDK=1
      shift
      ;;
    --no-package)
      PACKAGE=0
      shift
      ;;
    --rebuild-image)
      REBUILD_IMAGE=1
      shift
      ;;
    --image)
      [ $# -ge 2 ] || { echo "missing value for --image" >&2; exit 2; }
      IMAGE="$2"
      shift 2
      ;;
    --image=*)
      IMAGE="${1#*=}"
      shift
      ;;
    --jobs)
      [ $# -ge 2 ] || { echo "missing value for --jobs" >&2; exit 2; }
      JOBS="$2"
      shift 2
      ;;
    --jobs=*)
      JOBS="${1#*=}"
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
  arm64|x64|both) ;;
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

sha256_of() {
  if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$1" | awk '{print $1}'
  elif command -v shasum >/dev/null 2>&1; then
    shasum -a 256 "$1" | awk '{print $1}'
  else
    powershell -NoProfile -Command \
      "(Get-FileHash -Algorithm SHA256 -LiteralPath '$1').Hash.ToLower()"
  fi
}

mkdir -p "$SDK_DIR"

if [ -n "$SDK_PATH" ]; then
  [ -f "$SDK_PATH" ] || { echo "error: SDK archive not found: $SDK_PATH" >&2; exit 1; }
  sdk_name="$(basename "$SDK_PATH")"
  if [ ! -f "$SDK_DIR/$sdk_name" ] || ! cmp -s "$SDK_PATH" "$SDK_DIR/$sdk_name"; then
    echo "==> copying SDK into docker/sdk/"
    cp "$SDK_PATH" "$SDK_DIR/$sdk_name"
  fi
fi

if [ "$DOWNLOAD_SDK" -eq 1 ] && [ ! -f "$SDK_DIR/$SDK_FILE" ]; then
  echo "==> downloading $SDK_FILE"
  curl -fL --http1.1 --retry 5 --retry-all-errors --retry-delay 2 \
    -C - -o "$SDK_DIR/$SDK_FILE.part" "$SDK_URL"
  actual="$(sha256_of "$SDK_DIR/$SDK_FILE.part")"
  if [ "$actual" != "$SDK_URL_SHA256" ]; then
    rm -f "$SDK_DIR/$SDK_FILE.part"
    echo "error: SDK checksum mismatch (expected $SDK_URL_SHA256, got $actual)" >&2
    exit 1
  fi
  mv "$SDK_DIR/$SDK_FILE.part" "$SDK_DIR/$SDK_FILE"
fi

shopt -s nullglob
SDK_ARCHIVES=("$SDK_DIR"/MacOSX*.sdk.tar.*)
shopt -u nullglob

if [ "${#SDK_ARCHIVES[@]}" -eq 0 ]; then
  cat >&2 <<EOF
error: no macOS SDK found in docker/sdk/.

osxcross needs an Apple SDK, which cannot be redistributed with this repo.
Either:
  - run: bash docker/build_macos.sh --download-sdk
    (downloads the pinned community SDK; unofficial, check its license), or
  - copy a MacOSX*.sdk.tar.xz archive into docker/sdk/, or pass --sdk PATH.
    On a Mac with Xcode installed you can package one with
    osxcross tools/gen_sdk_package.sh.
EOF
  exit 1
fi
if [ "${#SDK_ARCHIVES[@]}" -gt 1 ]; then
  echo "error: multiple SDK archives in docker/sdk/; keep exactly one:" >&2
  printf '  %s\n' "${SDK_ARCHIVES[@]##*/}" >&2
  exit 1
fi

SDK_ARCHIVE="${SDK_ARCHIVES[0]}"
SDK_SHA256="$(sha256_of "$SDK_ARCHIVE")"
echo "==> SDK: ${SDK_ARCHIVE##*/} (sha256 $SDK_SHA256)"

DOCKER_PLATFORM_ARGS=(--platform linux/amd64)
DOCKER_USER_ARGS=()
if [ "$(uname -s)" = "Linux" ] && [ "$NO_USER" -eq 0 ]; then
  DOCKER_USER_ARGS=(--user "$(id -u):$(id -g)" -e HOME=/tmp)
fi

image_exists=0
if docker image inspect "$IMAGE" >/dev/null 2>&1; then
  image_exists=1
fi

if [ "$REBUILD_IMAGE" -eq 1 ] || [ "$image_exists" -eq 0 ]; then
  echo "==> building builder image (first build compiles osxcross; 20-40 min)"
  MSYS_NO_PATHCONV=1 docker build \
    "${DOCKER_PLATFORM_ARGS[@]}" \
    -f "$HOST_DOCKERFILE" \
    --build-arg "MACOS_SDK_SHA256=$SDK_SHA256" \
    --build-arg "JOBS=$JOBS" \
    -t "$IMAGE" \
    "$HOST_DOCKER_DIR"
else
  echo "==> reusing builder image: $IMAGE"
fi

verify_artifacts() {
  local build_dir="$1"
  local arch="$2"
  local app="$build_dir/dist/ImageViewer/ImageViewer.app"
  local zip

  echo "==> verifying $arch package"
  [ -d "$app" ] || { echo "error: missing bundle: $app" >&2; return 1; }
  file "$app/Contents/MacOS/ImageViewer"
  file "$build_dir/dist/ImageViewer/formattrans"

  if command -v otool >/dev/null 2>&1; then
    otool -L "$app/Contents/MacOS/ImageViewer" | sed -n '2,12p'
  fi

  rcodesign print-signature-info "$app" >/dev/null \
    || { echo "error: bundle is not code signed" >&2; return 1; }
  echo "bundle signature: ok"

  [ -f "$app/Contents/Resources/i18n_zh_CN.lang" ] \
    || { echo "error: bundle is missing i18n resources" >&2; return 1; }
  [ -f "$app/Contents/MacOS/ivplugin-host" ] \
    || { echo "error: bundle is missing ivplugin-host" >&2; return 1; }
  [ ! -e "$app/Contents/MacOS/plugins" ] \
    || { echo "error: bundle contains plugins/" >&2; return 1; }

  shopt -s nullglob
  for zip in "$build_dir"/dist/ImageViewer-*.zip; do
    unzip -l "$zip" | sed -n '1,12p'
    if unzip -Z1 "$zip" | grep -Eq '(^|/)plugins/|\.lic$'; then
      echo "error: $zip contains plugin files" >&2
      return 1
    fi
    echo "archive: $zip ($(du -h "$zip" | awk '{print $1}'))"
  done
  shopt -u nullglob
}

run_build() {
  local arch="$1"
  local build_dir="$2"
  local cmd="cmake -S . -B '$build_dir' -G Ninja"
  local arg

  cmd+=" -DCMAKE_BUILD_TYPE=Release"
  cmd+=" -DCMAKE_TOOLCHAIN_FILE=cmake/osxcross-macos.cmake"
  cmd+=" -DCODESIGN_EXECUTABLE=/usr/local/bin/rcodesign -DCODESIGN_ARGS=sign"
  for arg in \
    -DWITH_GIFLIB=ON \
    -DWITH_LIBWEBP=ON \
    -DWITH_LIBHEIF=ON \
    -DWITH_LIBRAW=ON; do
    cmd+=" '$arg'"
  done
  cmd+="; cmake --build '$build_dir' --parallel \"\$(nproc)\""
  if [ "$PACKAGE" -eq 1 ]; then
    cmd+="; cmake --build '$build_dir' --target package_ImageViewApp_portable"
  fi

  echo "==> building macos-$arch"
  MSYS_NO_PATHCONV=1 docker run --rm "${DOCKER_PLATFORM_ARGS[@]}" \
    ${DOCKER_USER_ARGS[@]+"${DOCKER_USER_ARGS[@]}"} \
    -e "OSXCROSS_ARCH=$arch" \
    -v "$HOST_ROOT:/src" -w /src \
    "$IMAGE" \
    bash -c "$cmd"

  if [ "$PACKAGE" -eq 1 ]; then
    MSYS_NO_PATHCONV=1 docker run --rm "${DOCKER_PLATFORM_ARGS[@]}" \
      ${DOCKER_USER_ARGS[@]+"${DOCKER_USER_ARGS[@]}"} \
      -e "OSXCROSS_ARCH=$arch" \
      -v "$HOST_ROOT:/src" -w /src \
      "$IMAGE" \
      bash -c "set -e; $(declare -f verify_artifacts); verify_artifacts '$build_dir' '$arch'"
  fi
}

if [ "$ARCH" = "both" ] || [ "$ARCH" = "arm64" ]; then
  run_build "arm64" "build-docker-macos-arm64"
fi

if [ "$ARCH" = "both" ] || [ "$ARCH" = "x64" ]; then
  run_build "x64" "build-docker-macos-x64"
fi

if [ "$PACKAGE" -eq 1 ]; then
  shopt -s nullglob
  for file in "$ROOT"/build-docker-macos-*/dist/ImageViewer-*.zip; do
    echo "package: $file"
  done
  shopt -u nullglob
fi

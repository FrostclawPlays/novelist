#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 FrostclawPlays
#
# Installs everything needed to build Novelist with the package manager of the
# running Linux distribution. Run ./scripts/install-deps.sh --help for options.

set -eu

usage() {
    cat <<'EOF'
Usage: scripts/install-deps.sh [options]

Installs the compiler, CMake, Qt 6, and (optionally) Enchant and a dictionary.

Options:
  --with-tests         also install Xvfb and xdotool, which the drag and drop test needs
  --no-spell           skip Enchant and the dictionary (the program builds without spell checking)
  --no-dictionary      install Enchant but no dictionary
  --dictionary NAME    install this dictionary package instead of the English one
  --yes                do not ask for confirmation
  --print              show the commands without running them
  -h, --help           show this text

The distribution is read from /etc/os-release. Set NOVELIST_OS_RELEASE to read
another file.
EOF
}

with_tests=0
spell=1
dictionary=1
dictionary_package=
assume_yes=0
print_only=0

while [ $# -gt 0 ]; do
    case "$1" in
        --with-tests) with_tests=1 ;;
        --no-spell) spell=0 ;;
        --no-dictionary) dictionary=0 ;;
        --dictionary)
            [ $# -ge 2 ] || { echo "--dictionary needs a package name" >&2; exit 2; }
            dictionary_package=$2
            shift
            ;;
        --yes | -y) assume_yes=1 ;;
        --print) print_only=1 ;;
        -h | --help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

os_release=${NOVELIST_OS_RELEASE:-/etc/os-release}
if [ ! -r "$os_release" ]; then
    echo "Cannot read $os_release, so the distribution is unknown." >&2
    echo "See the requirements table in README.md and install the equivalents by hand." >&2
    exit 1
fi

ID=
ID_LIKE=
VERSION_ID=
VERSION_CODENAME=
UBUNTU_CODENAME=
PRETTY_NAME=
# shellcheck disable=SC1090
. "$os_release"
family=" $ID $ID_LIKE "

has_family() {
    case "$family" in *" $1 "*) return 0 ;; esac
    return 1
}

manager=
if has_family ubuntu || has_family debian; then
    manager=apt
elif has_family fedora || has_family rhel || has_family centos; then
    manager=dnf
elif has_family arch; then
    manager=pacman
elif has_family suse || has_family opensuse || has_family sles; then
    manager=zypper
elif has_family alpine; then
    manager=apk
elif has_family void; then
    manager=xbps
elif has_family gentoo; then
    manager=emerge
elif has_family nixos; then
    manager=nix
fi

if [ -z "$manager" ]; then
    echo "Unsupported distribution: ${PRETTY_NAME:-$ID}." >&2
    echo "See the requirements table in README.md and install the equivalents by hand." >&2
    exit 1
fi

# Releases that ship a Qt older than 6.4 cannot build Novelist.
too_old=
case "$manager" in
    apt)
        codename=${UBUNTU_CODENAME:-$VERSION_CODENAME}
        case "$codename" in
            xenial | bionic | focal | jammy) too_old="$PRETTY_NAME is based on Ubuntu $codename, which ships Qt 6.2 or older. Novelist needs Qt 6.4 or newer (Ubuntu 24.04, Debian 12, or later)." ;;
        esac
        if [ "$ID" = debian ] && [ -n "$VERSION_ID" ] && [ "${VERSION_ID%%.*}" -lt 12 ] 2>/dev/null; then
            too_old="Debian $VERSION_ID ships Qt 6.3 or older. Novelist needs Qt 6.4 or newer (Debian 12 or later)."
        fi
        ;;
esac
if [ -n "$too_old" ]; then
    echo "$too_old" >&2
    exit 1
fi

# Package lists, one package per word.
install_cmd=
dictionary_cmd=
extra_note=
case "$manager" in
    apt)
        packages="build-essential cmake pkg-config qt6-base-dev"
        [ $spell -eq 1 ] && packages="$packages libenchant-2-dev"
        [ $with_tests -eq 1 ] && packages="$packages xvfb xdotool"
        dictionary_default=hunspell-en-us
        yes_flag="-y"
        install_cmd="apt-get install"
        refresh_cmd="apt-get update"
        if has_family ubuntu; then
            extra_note="libenchant-2-dev lives in the universe component on Ubuntu. If apt cannot find it, run: sudo add-apt-repository universe"
        fi
        ;;
    dnf)
        packages="gcc-c++ make cmake pkgconf-pkg-config qt6-qtbase-devel"
        [ $spell -eq 1 ] && packages="$packages enchant2-devel"
        [ $with_tests -eq 1 ] && packages="$packages xorg-x11-server-Xvfb xdotool"
        dictionary_default=hunspell-en
        yes_flag="-y"
        install_cmd="dnf install"
        refresh_cmd=
        ;;
    pacman)
        packages="base-devel cmake pkgconf qt6-base"
        [ $spell -eq 1 ] && packages="$packages enchant hunspell"
        [ $with_tests -eq 1 ] && packages="$packages xorg-server-xvfb xdotool"
        dictionary_default=hunspell-en_us
        yes_flag="--noconfirm"
        install_cmd="pacman -S --needed"
        refresh_cmd=
        extra_note="If pacman reports 404 errors, the package database is out of date. Update the system first with: sudo pacman -Syu"
        ;;
    zypper)
        packages="gcc-c++ make cmake pkg-config 'cmake(Qt6Widgets)' 'cmake(Qt6Test)'"
        [ $spell -eq 1 ] && packages="$packages 'pkgconfig(enchant-2)'"
        [ $with_tests -eq 1 ] && packages="$packages xorg-x11-server-Xvfb xdotool"
        dictionary_default=myspell-en_US
        yes_flag="--non-interactive"
        install_cmd="zypper"
        refresh_cmd=
        ;;
    apk)
        packages="build-base cmake pkgconf qt6-qtbase-dev"
        [ $spell -eq 1 ] && packages="$packages enchant2-dev"
        dictionary_default=hunspell-en-us
        yes_flag=
        install_cmd="apk add"
        refresh_cmd=
        ;;
    xbps)
        packages="base-devel cmake pkg-config qt6-base-devel"
        [ $spell -eq 1 ] && packages="$packages enchant2-devel enchant2-hunspell"
        dictionary_default=hunspell-en_US
        yes_flag="-y"
        install_cmd="xbps-install -S"
        refresh_cmd=
        ;;
esac

if [ "$manager" = emerge ]; then
    cat <<'EOF'
Gentoo: install the packages below with emerge. The Qt widgets and gui USE flags
are enabled by default.

  sudo emerge --ask --noreplace dev-build/cmake dev-qt/qtbase:6 app-text/enchant:2 app-dicts/myspell-en

Leave out app-text/enchant:2 to build without spell checking.
EOF
    exit 0
fi

if [ "$manager" = nix ]; then
    cat <<'EOF'
NixOS: Novelist has no Nix expression yet. Enter a shell with the build tools, then
follow the generic build steps in README.md:

  nix-shell -p cmake gnumake pkg-config qt6.qtbase enchant hunspellDicts.en_US
EOF
    exit 0
fi

if [ -n "$dictionary_package" ]; then
    dictionary_default=$dictionary_package
fi

if [ $with_tests -eq 1 ] && { [ "$manager" = apk ] || [ "$manager" = xbps ]; }; then
    echo "Note: --with-tests has no effect on $manager. Install Xvfb and xdotool by hand to run the drag and drop test." >&2
fi

sudo_cmd=
if [ "$(id -u)" -ne 0 ] || [ $print_only -eq 1 ]; then
    if [ $print_only -eq 1 ] || command -v sudo > /dev/null 2>&1; then
        sudo_cmd="sudo "
    elif command -v doas > /dev/null 2>&1; then
        sudo_cmd="doas "
    else
        echo "This script needs root rights and found neither sudo nor doas." >&2
        exit 1
    fi
fi

# install_line FLAG PACKAGES prints the install command. FLAG is the option that
# answers the package manager's own prompt, or nothing.
install_line() {
    case "$manager" in
        zypper) printf '%szypper%s install %s' "$sudo_cmd" "${1:+ $1}" "$2" ;;
        *) printf '%s%s%s %s' "$sudo_cmd" "$install_cmd" "${1:+ $1}" "$2" ;;
    esac
}

install_dictionary=0
[ $spell -eq 1 ] && [ $dictionary -eq 1 ] && install_dictionary=1

echo "Distribution: ${PRETTY_NAME:-$ID} (package manager: $manager)"
echo
echo "Commands:"
[ -n "${refresh_cmd:-}" ] && echo "  ${sudo_cmd}${refresh_cmd}"
echo "  $(install_line "" "$packages")"
[ $install_dictionary -eq 1 ] && echo "  $(install_line "" "$dictionary_default")"
echo

if [ $print_only -eq 1 ]; then
    [ -n "$extra_note" ] && echo "Note: $extra_note"
    exit 0
fi

if [ $assume_yes -eq 0 ]; then
    printf 'Run these commands? [y/N] '
    read -r answer
    case "$answer" in y | Y | yes | YES) ;; *) echo "Cancelled."; exit 1 ;; esac
fi

if [ -n "${refresh_cmd:-}" ]; then
    # shellcheck disable=SC2086
    ${sudo_cmd}${refresh_cmd}
fi
if ! eval "$(install_line "$yes_flag" "$packages")"; then
    [ -n "$extra_note" ] && echo "Note: $extra_note" >&2
    exit 1
fi

if [ $install_dictionary -eq 1 ]; then
    if ! eval "$(install_line "$yes_flag" "$dictionary_default")"; then
        echo "The dictionary package '$dictionary_default' could not be installed." >&2
        echo "Spell checking needs a dictionary for the language of the project." >&2
        echo "Install one by hand or rerun with --dictionary NAME." >&2
    fi
fi

echo
problems=0
if command -v pkg-config > /dev/null 2>&1; then
    if pkg-config --exists Qt6Widgets; then
        if ! pkg-config --atleast-version=6.4 Qt6Widgets; then
            echo "Qt $(pkg-config --modversion Qt6Widgets) is installed, but Novelist needs 6.4 or newer." >&2
            problems=1
        fi
    else
        echo "pkg-config does not find Qt6Widgets. Check that the Qt 6 development package is installed." >&2
        problems=1
    fi
fi
if command -v cmake > /dev/null 2>&1; then
    cmake_version=$(cmake --version | sed -n '1s/[^0-9]*\([0-9][0-9.]*\).*/\1/p')
    major=${cmake_version%%.*}
    rest=${cmake_version#*.}
    minor=${rest%%.*}
    if [ "${major:-0}" -lt 3 ] || { [ "${major:-0}" -eq 3 ] && [ "${minor:-0}" -lt 21 ]; }; then
        echo "CMake $cmake_version is installed, but Novelist needs 3.21 or newer." >&2
        problems=1
    fi
fi
if [ $problems -eq 0 ]; then
    echo "Dependencies are in place. Build with:"
    echo "  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release"
    echo "  cmake --build build -j\"\$(nproc)\""
fi
exit $problems

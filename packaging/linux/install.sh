#!/bin/bash
# Installs the plug-ins of this package for the current user:
#   VST3            -> ~/.vst3
#   standalone apps -> ~/.local/bin
# Running it again with a newer package updates the installation.
#
#   ./install.sh                        choose from a list (installs everything when there is no terminal)
#   ./install.sh --all                  install everything, no questions
#   ./install.sh --plugins aireq,goldrack
#   ./install.sh --list                 show the plug-ins in this package
#   ./install.sh --no-standalone        install only the VST3 plug-ins
#   ./install.sh --uninstall [options]  remove instead of install (same options; this is what uninstall.sh does)
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LIST="$HERE/plugins.tsv"   # id, name, version, VST3 folder, standalone file, command (tab separated)

mode=install
all=0
standalone=1
only=""
show_list=0

while [ $# -gt 0 ]; do
    case "$1" in
        --uninstall) mode=uninstall ;;
        --all) all=1 ;;
        --list) show_list=1 ;;
        --no-standalone) standalone=0 ;;
        --plugins) shift; only="${1:-}" ;;
        --plugins=*) only="${1#--plugins=}" ;;
        -h|--help) sed -n '2,13p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "Unknown option: $1 (try --help)" >&2; exit 2 ;;
    esac
    shift
done

ids=(); names=(); versions=(); vst3s=(); apps=(); cmds=()
while IFS=$'\t' read -r id name version vst3 app cmd; do
    [ -n "$id" ] || continue
    ids+=("$id"); names+=("$name"); versions+=("$version"); vst3s+=("$vst3"); apps+=("$app"); cmds+=("$cmd")
done < "$LIST"

if [ "${#ids[@]}" -eq 0 ]; then
    echo "No plug-ins found in $LIST" >&2
    exit 1
fi

if [ "$show_list" -eq 1 ]; then
    for i in "${!ids[@]}"; do
        printf '%s\t%s %s\n' "${ids[$i]}" "${names[$i]}" "${versions[$i]}"
    done
    exit 0
fi

# Which plug-ins: indexes in selected[]
selected=()
if [ -n "$only" ]; then
    IFS=',' read -r -a wanted <<< "$only"
    for w in "${wanted[@]}"; do
        found=-1
        for i in "${!ids[@]}"; do
            [ "${ids[$i]}" = "$w" ] && found="$i"
        done
        if [ "$found" -lt 0 ]; then
            echo "Unknown plug-in '$w'. Available: ${ids[*]}" >&2
            exit 2
        fi
        selected+=("$found")
    done
elif [ "$all" -eq 1 ] || [ "${#ids[@]}" -eq 1 ] || [ ! -t 0 ]; then
    for i in "${!ids[@]}"; do selected+=("$i"); done
else
    echo "Plug-ins in this package:"
    for i in "${!ids[@]}"; do
        printf '  %d) %s %s\n' "$((i + 1))" "${names[$i]}" "${versions[$i]}"
    done
    read -r -p "Numbers to ${mode} (for example: 1 2), or a for all [a]: " answer
    answer="${answer:-a}"
    if [ "$answer" = "a" ] || [ "$answer" = "A" ]; then
        for i in "${!ids[@]}"; do selected+=("$i"); done
    else
        for n in $answer; do
            if ! [[ "$n" =~ ^[0-9]+$ ]] || [ "$n" -lt 1 ] || [ "$n" -gt "${#ids[@]}" ]; then
                echo "Not a valid number: $n" >&2
                exit 2
            fi
            selected+=("$((n - 1))")
        done
    fi
fi

if [ "${#selected[@]}" -eq 0 ]; then
    echo "Nothing selected."
    exit 0
fi

VST3_DIR="$HOME/.vst3"
BIN_DIR="$HOME/.local/bin"

for i in "${selected[@]}"; do
    if [ "$mode" = "uninstall" ]; then
        rm -rf "$VST3_DIR/${vst3s[$i]}" "$BIN_DIR/${cmds[$i]}"
        echo "${names[$i]} removed."
    else
        mkdir -p "$VST3_DIR" "$BIN_DIR"
        rm -rf "$VST3_DIR/${vst3s[$i]}"
        cp -R "$HERE/${ids[$i]}/${vst3s[$i]}" "$VST3_DIR/"
        echo "${names[$i]} ${versions[$i]} installed:"
        echo "  VST3:       $VST3_DIR/${vst3s[$i]}"
        if [ "$standalone" -eq 1 ]; then
            install -m 755 "$HERE/${ids[$i]}/${apps[$i]}" "$BIN_DIR/${cmds[$i]}"
            echo "  Standalone: $BIN_DIR/${cmds[$i]}"
        fi
    fi
done

[ "$mode" = "install" ] && echo "Restart your DAW so it rescans the plug-ins."
exit 0

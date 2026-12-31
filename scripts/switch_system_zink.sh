#!/usr/bin/env bash
# Toggle full-system graphics stack between:
#   - Pure upstream Mesa Zink (maleoon910-vkonvk, zero maleoon910-wayland-compat interceptors)
#   - Legacy maleoon910-wayland-compat stack (1-command full rollback)
#
# NEVER deletes or modifies /usr/lib64/maleoon910/ or GPU firmware.
#
# Usage:
#   sudo ./scripts/switch_system_zink.sh enable    # switch system default to pure Mesa Zink
#   sudo ./scripts/switch_system_zink.sh restore   # rollback to maleoon910-wayland-compat
#   ./scripts/switch_system_zink.sh status         # show current active mode

set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BACKUP_DIR="/var/lib/maleoon910-vkonvk-backup"

F_VK="/etc/vulkan/icd.d/maleoon_vulkan.json"
F_EGL="/usr/share/glvnd/egl_vendor.d/10_maleoon910.json"
F_GBM="/usr/lib64/gbm/hisi-dpu_gbm.so"
F_ENV="/etc/environment.d/90-kwin-hisi-drm.conf"
F_OUR_ICD="/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json"

cmd="${1:-status}"

show_status() {
    echo "=== Maleoon 910 System Graphics Mode ==="
    printf "  vkonvk ICD installed : %s\n" "$([ -f "$F_OUR_ICD" ] && echo YES || echo NO)"
    printf "  Compat Vulkan ICD    : %s\n" "$([ -f "$F_VK" ] && echo ACTIVE || echo masked)"
    printf "  Compat EGL vendor    : %s\n" "$([ -f "$F_EGL" ] && echo ACTIVE || echo masked)"
    printf "  Compat GBM backend   : %s\n" "$([ -f "$F_GBM" ] && echo ACTIVE || echo masked)"
    if [ ! -f "$F_VK" ] && [ ! -f "$F_EGL" ] && [ ! -f "$F_GBM" ] && [ -f "$F_OUR_ICD" ]; then
        echo "  Active Mode          : PURE MESA ZINK (maleoon910-vkonvk, Vulkan 1.3)"
    else
        echo "  Active Mode          : LEGACY COMPAT LAYER (maleoon910-wayland-compat)"
    fi
}

case "$cmd" in
status)
    show_status
    ;;
enable)
    if [[ $EUID -ne 0 ]]; then
        echo "ERROR: Run with sudo: sudo $0 enable" >&2
        exit 1
    fi
    if [[ ! -f "$F_OUR_ICD" ]]; then
        "$REPO_DIR/scripts/install_system.sh"
    fi

    install -d -m 755 "$BACKUP_DIR"

    for f in "$F_VK" "$F_EGL" "$F_GBM"; do
        base="$(basename "$f")"
        if [[ -f "$f" ]]; then
            [[ ! -f "$BACKUP_DIR/$base" ]] && cp -a "$f" "$BACKUP_DIR/$base"
            rm -f "$f"
            echo "[zink-switch] Masked compat hook: $f -> $BACKUP_DIR/$base"
        fi
    done

    if [[ -f "$F_ENV" && ! -f "$BACKUP_DIR/$(basename "$F_ENV")" ]]; then
        cp -a "$F_ENV" "$BACKUP_DIR/$(basename "$F_ENV")"
    fi
    cat > "$F_ENV" << 'EOF'
# Kirin 9000C (Maleoon 910 / charlotte-dpu) pure upstream Mesa Zink session defaults.
# Managed by maleoon910-vkonvk/scripts/switch_system_zink.sh (restore via: sudo switch_system_zink.sh restore).
# - KWIN_DRM_USE_MODIFIERS=0: use linear scanout BOs on charlotte-dpu
# - KWIN_DISABLE_VULKAN=1: use KWin's mature OpenGL/Zink compositor backend
# - XWAYLAND_NO_GLAMOR intentionally omitted: hardware Xwayland Glamor + DRI3 + GLX 4.0 enabled!
KWIN_DRM_USE_MODIFIERS=0
KWIN_DISABLE_VULKAN=1
EOF
    chmod 644 "$F_ENV"
    ldconfig

    echo ""
    show_status
    echo ""
    echo "[zink-switch] Done! Log out and log back in (or reboot) to enter pure Mesa Zink."
    echo "[zink-switch] Instant rollback (even from Ctrl+Alt+F3 TTY):"
    echo "    sudo $REPO_DIR/scripts/switch_system_zink.sh restore"
    ;;
restore)
    if [[ $EUID -ne 0 ]]; then
        echo "ERROR: Run with sudo: sudo $0 restore" >&2
        exit 1
    fi
    for f in "$F_VK" "$F_EGL" "$F_GBM" "$F_ENV"; do
        base="$(basename "$f")"
        if [[ -f "$BACKUP_DIR/$base" ]]; then
            cp -a "$BACKUP_DIR/$base" "$f"
            echo "[zink-switch] Restored: $f"
        fi
    done
    ldconfig
    echo ""
    show_status
    echo "[zink-switch] Restored maleoon910-wayland-compat cleanly. Reboot or re-login to take effect."
    ;;
*)
    echo "Usage: $0 {status|enable|restore}" >&2
    exit 1
    ;;
esac

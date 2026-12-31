#!/usr/bin/env bash
# Toggle full-system graphics stack between:
#   - Pure upstream Mesa Zink (maleoon910-vkonvk, zero maleoon910-wayland-compat interceptors)
#   - Legacy maleoon910-wayland-compat stack (1-command full rollback)
#
# NEVER deletes or modifies /usr/lib64/maleoon910/ or GPU firmware.
#
# Usage:
#   sudo ./scripts/switch_system_zink.sh enable        # switch system default to pure Mesa Zink
#   sudo ./scripts/switch_system_zink.sh test [sec]    # enable + arm auto-rollback boot watchdog (default 75s)
#   sudo ./scripts/switch_system_zink.sh confirm       # disarm watchdog once pure Zink desktop is confirmed working
#   sudo ./scripts/switch_system_zink.sh restore       # rollback to maleoon910-wayland-compat
#   ./scripts/switch_system_zink.sh status             # show current active mode

set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BACKUP_DIR="/var/lib/maleoon910-vkonvk-backup"

F_VK="/etc/vulkan/icd.d/maleoon_vulkan.json"
F_EGL="/usr/share/glvnd/egl_vendor.d/10_maleoon910.json"
F_GBM="/usr/lib64/gbm/hisi-dpu_gbm.so"
F_ENV="/etc/environment.d/90-kwin-hisi-drm.conf"
F_OUR_ICD="/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json"
WD_SVC="/etc/systemd/system/maleoon-zink-watchdog.service"
WD_TMR="/etc/systemd/system/maleoon-zink-watchdog.timer"

cmd="${1:-status}"

show_status() {
    echo "=== Maleoon 910 System Graphics Mode ==="
    printf "  vkonvk ICD installed : %s\n" "$([ -f "$F_OUR_ICD" ] && echo YES || echo NO)"
    printf "  Compat Vulkan ICD    : %s\n" "$([ -f "$F_VK" ] && echo ACTIVE || echo masked)"
    printf "  Compat EGL vendor    : %s\n" "$([ -f "$F_EGL" ] && echo ACTIVE || echo masked)"
    printf "  Compat GBM backend   : %s\n" "$([ -f "$F_GBM" ] && echo ACTIVE || echo masked)"
    printf "  Boot watchdog armed  : %s\n" "$([ -f "$WD_TMR" ] && echo "YES (run 'sudo $0 confirm' to disarm)" || echo NO)"
    if [ ! -f "$F_VK" ] && [ ! -f "$F_EGL" ] && [ ! -f "$F_GBM" ] && [ -f "$F_OUR_ICD" ]; then
        echo "  Active Mode          : PURE MESA ZINK (maleoon910-vkonvk, Vulkan 1.3)"
    else
        echo "  Active Mode          : LEGACY COMPAT LAYER (maleoon910-wayland-compat)"
    fi
}

disarm_watchdog() {
    systemctl stop maleoon-zink-watchdog.timer maleoon-zink-watchdog.service 2>/dev/null || true
    systemctl disable maleoon-zink-watchdog.timer 2>/dev/null || true
    rm -f "$WD_TMR" "$WD_SVC"
    systemctl daemon-reload 2>/dev/null || true
}

do_enable() {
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
    command -v restorecon >/dev/null 2>&1 && restorecon /etc/ld.so.cache 2>/dev/null || true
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
    do_enable
    echo ""
    show_status
    echo ""
    echo "[zink-switch] Done! Reboot (or log out and log back in) to enter pure Mesa Zink."
    echo "[zink-switch] Instant rollback (even from Ctrl+Alt+F3 TTY):"
    echo "    sudo $REPO_DIR/scripts/switch_system_zink.sh restore"
    ;;
test)
    if [[ $EUID -ne 0 ]]; then
        echo "ERROR: Run with sudo: sudo $0 test [seconds]" >&2
        exit 1
    fi
    timeout_sec="${2:-75}"
    do_enable

    WD_SCRIPT="$BACKUP_DIR/watchdog-restore.sh"
    cat > "$WD_SCRIPT" << EOF
#!/usr/bin/env bash
set -u
echo "<3>maleoon-zink-watchdog: Unconfirmed boot after ${timeout_sec}s; restoring maleoon910-wayland-compat and rebooting" > /dev/kmsg 2>/dev/null || true
logger -t maleoon-zink-watchdog "Unconfirmed boot after ${timeout_sec}s; restoring maleoon910-wayland-compat and rebooting"
cp -a "${BACKUP_DIR}/maleoon_vulkan.json" "${F_VK}" 2>/dev/null || true
cp -a "${BACKUP_DIR}/10_maleoon910.json" "${F_EGL}" 2>/dev/null || true
cp -a "${BACKUP_DIR}/hisi-dpu_gbm.so" "${F_GBM}" 2>/dev/null || true
cp -a "${BACKUP_DIR}/90-kwin-hisi-drm.conf" "${F_ENV}" 2>/dev/null || true
rm -f "${WD_TMR}" "${WD_SVC}" /etc/systemd/system/timers.target.wants/maleoon-zink-watchdog.timer
/usr/sbin/ldconfig
command -v restorecon >/dev/null 2>&1 && restorecon /etc/ld.so.cache 2>/dev/null || true
/usr/bin/systemctl reboot --no-block
EOF
    chmod 755 "$WD_SCRIPT"

    cat > "$WD_SVC" << EOF
[Unit]
Description=Maleoon 910 Pure-Zink Auto-Rollback Watchdog
DefaultDependencies=no
After=local-fs.target

[Service]
Type=oneshot
ExecStart=/usr/bin/bash ${WD_SCRIPT}
EOF
    cat > "$WD_TMR" << EOF
[Unit]
Description=Maleoon 910 Pure-Zink Auto-Rollback Watchdog Timer (${timeout_sec}s)

[Timer]
OnBootSec=${timeout_sec}s
AccuracySec=1s
Unit=maleoon-zink-watchdog.service

[Install]
WantedBy=timers.target
EOF
    chmod 644 "$WD_SVC" "$WD_TMR"
    systemctl daemon-reload
    systemctl enable maleoon-zink-watchdog.timer

    echo ""
    show_status
    echo ""
    echo "[zink-switch] SAFE TEST MODE ARMED (${timeout_sec}s boot watchdog)!"
    echo "[zink-switch] 1. Reboot now to test pure Mesa Zink."
    echo "[zink-switch] 2. Once you see the desktop and verify everything works, disarm the watchdog:"
    echo "    sudo $REPO_DIR/scripts/switch_system_zink.sh confirm"
    echo "[zink-switch] 3. If the screen ever stays black, simply wait ${timeout_sec}s — the watchdog"
    echo "                 will automatically restore maleoon910-wayland-compat and reboot cleanly!"
    ;;
confirm)
    if [[ $EUID -ne 0 ]]; then
        echo "ERROR: Run with sudo: sudo $0 confirm" >&2
        exit 1
    fi
    disarm_watchdog
    echo "[zink-switch] Boot watchdog disarmed and removed. Pure Mesa Zink is now permanent!"
    show_status
    ;;
restore)
    if [[ $EUID -ne 0 ]]; then
        echo "ERROR: Run with sudo: sudo $0 restore" >&2
        exit 1
    fi
    disarm_watchdog
    for f in "$F_VK" "$F_EGL" "$F_GBM" "$F_ENV"; do
        base="$(basename "$f")"
        if [[ -f "$BACKUP_DIR/$base" ]]; then
            cp -a "$BACKUP_DIR/$base" "$f"
            echo "[zink-switch] Restored: $f"
        fi
    done
    ldconfig
    command -v restorecon >/dev/null 2>&1 && restorecon /etc/ld.so.cache 2>/dev/null || true
    echo ""
    show_status
    echo "[zink-switch] Restored maleoon910-wayland-compat cleanly. Reboot or re-login to take effect."
    ;;
*)
    echo "Usage: $0 {status|enable|test [seconds]|confirm|restore}" >&2
    exit 1
    ;;
esac

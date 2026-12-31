#!/usr/bin/env bash
# Toggle full-system graphics stack between:
#   - Pure upstream Mesa Zink (maleoon910-vkonvk, zero maleoon910-wayland-compat interceptors)
#   - Legacy maleoon910-wayland-compat stack (1-command full rollback)
#
# Also works seamlessly with GRUB boot entry `kirin-mainline-test` (`maleoon.mode=zink
# maleoon.zink_watchdog=300`) managed by maleoon-graphics-mode.service.
#
# NEVER deletes or modifies /usr/lib64/maleoon910/ or GPU firmware.
#
# Usage:
#   sudo ./scripts/switch_system_zink.sh enable        # make pure Mesa Zink the permanent daily default
#   sudo ./scripts/switch_system_zink.sh test [sec]    # switch + arm auto-rollback watchdog (default 300s)
#   sudo ./scripts/switch_system_zink.sh confirm       # disarm watchdog (works for GRUB test boot too!)
#   sudo ./scripts/switch_system_zink.sh restore       # rollback to maleoon910-wayland-compat
#   ./scripts/switch_system_zink.sh status             # show current active mode & watchdog state

set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BACKUP_DIR="/var/lib/maleoon910-vkonvk-backup"

F_VK="/etc/vulkan/icd.d/maleoon_vulkan.json"
F_EGL="/usr/share/glvnd/egl_vendor.d/10_maleoon910.json"
F_GBM="/usr/lib64/gbm/hisi-dpu_gbm.so"
for _g in /usr/lib64/gbm/hisi-dpu_gbm.so /usr/lib/aarch64-linux-gnu/gbm/hisi-dpu_gbm.so /usr/lib/gbm/hisi-dpu_gbm.so; do
    if [[ -f "$_g" ]]; then
        F_GBM="$_g"
        break
    fi
done
F_ENV="/etc/environment.d/90-kwin-hisi-drm.conf"
F_DRIRC="/usr/share/drirc.d/90-maleoon910-zink.conf"
F_OUR_ICD="/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json"
F_DEFAULT_ZINK="/etc/maleoon910-zink-default"
RUN_WD_FILE="/run/maleoon-zink-watchdog-sec"
RUN_CONFIRM_FILE="/run/maleoon-zink-confirmed"
WD_TMR="/etc/systemd/system/maleoon-zink-watchdog.timer"

cmd="${1:-status}"

show_status() {
    local grub_zink="NO"
    if grep -q "maleoon.mode=zink" /proc/cmdline 2>/dev/null; then
        grub_zink="YES (booted via GRUB Mesa Zink entry)"
    fi
    local ksoft="0"
    [[ -r /sys/kernel/charlotte_deadman/soft_reboot ]] && ksoft="$(cat /sys/kernel/charlotte_deadman/soft_reboot 2>/dev/null || echo 0)"
    local wd_armed="NO"
    if [[ -f "$WD_TMR" ]] || ([[ -f "$RUN_WD_FILE" && ! -f "$RUN_CONFIRM_FILE" ]]) || [[ "${ksoft:-0}" != "0" ]]; then
        local sec="?"
        [[ -r "$RUN_WD_FILE" ]] && sec="$(cat "$RUN_WD_FILE" 2>/dev/null || echo "?")"
        wd_armed="YES (userspace=${sec}s, kernel_soft_reboot=${ksoft}s; run 'sudo maleoon-zink-confirm' to disarm)"
    fi

    echo "=== Maleoon 910 System Graphics Mode ==="
    printf "  GRUB Mesa Zink boot  : %s\n" "$grub_zink"
    printf "  Daily default mode   : %s\n" "$([ -f "$F_DEFAULT_ZINK" ] && echo "PURE MESA ZINK" || echo "LEGACY COMPAT LAYER")"
    printf "  vkonvk ICD installed : %s\n" "$([ -f "$F_OUR_ICD" ] && echo YES || echo NO)"
    printf "  Mesa drirc.d Zink    : %s\n" "$([ -f "$F_DRIRC" ] && echo ACTIVE || echo inactive)"
    printf "  Compat Vulkan ICD    : %s\n" "$([ -f "$F_VK" ] && echo ACTIVE || echo masked)"
    printf "  Compat EGL vendor    : %s\n" "$([ -f "$F_EGL" ] && echo ACTIVE || echo masked)"
    printf "  Compat GBM backend   : %s\n" "$([ -f "$F_GBM" ] && echo ACTIVE || echo masked)"
    printf "  Auto-rollback armed  : %s\n" "$wd_armed"
    if [ ! -f "$F_VK" ] && [ ! -f "$F_EGL" ] && [ ! -f "$F_GBM" ] && [ -f "$F_OUR_ICD" ]; then
        echo "  Active Mode          : PURE MESA ZINK (maleoon910-vkonvk, Vulkan 1.4)"
    else
        echo "  Active Mode          : LEGACY COMPAT LAYER (maleoon910-wayland-compat)"
    fi
}

disarm_watchdog() {
    touch "$RUN_CONFIRM_FILE" 2>/dev/null || true
    rm -f "$RUN_WD_FILE" 2>/dev/null || true
    [[ -w /sys/kernel/charlotte_deadman/soft_reboot ]] && echo 0 > /sys/kernel/charlotte_deadman/soft_reboot 2>/dev/null || true
    [[ -w /sys/kernel/charlotte_deadman/timeout ]]     && echo 0 > /sys/kernel/charlotte_deadman/timeout 2>/dev/null || true
    systemctl stop maleoon-zink-watchdog.timer maleoon-zink-watchdog.service 2>/dev/null || true
    if [[ -f "$WD_TMR" ]]; then
        systemctl disable maleoon-zink-watchdog.timer 2>/dev/null || true
        rm -f "$WD_TMR"
        systemctl daemon-reload 2>/dev/null || true
    fi
}

do_enable() {
    if [[ ! -f "$F_OUR_ICD" ]]; then
        if [[ -x "$REPO_DIR/scripts/install_system.sh" ]]; then
            "$REPO_DIR/scripts/install_system.sh"
        else
            echo "ERROR: $F_OUR_ICD not found. Install maleoon910-vkonvk first." >&2
            exit 1
        fi
    fi
    if command -v maleoon-vkonvk-sync-vendor >/dev/null 2>&1; then
        maleoon-vkonvk-sync-vendor || true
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
        if ! grep -q "pure upstream Mesa Zink" "$F_ENV" 2>/dev/null; then
            cp -a "$F_ENV" "$BACKUP_DIR/$(basename "$F_ENV")"
        fi
    fi
    cat > "$F_ENV" << 'EOF'
# Kirin 9000C (Maleoon 910 / charlotte-dpu) pure upstream Mesa Zink session defaults.
# Managed by maleoon910-vkonvk/scripts/switch_system_zink.sh (restore via: sudo switch_system_zink.sh restore).
# - KWIN_DRM_USE_MODIFIERS=0: use linear scanout BOs on charlotte-dpu
# - KWIN_DISABLE_VULKAN=1: use KWin's mature OpenGL/Zink compositor backend
# - MESA_LOADER_DRIVER_OVERRIDE=zink: fast-paths Wayland/surfaceless EGL Zink init
#   (while /usr/share/drirc.d/90-maleoon910-zink.conf cleanly selects zink for
#   kernel_driver="hisi-dpu" even in cap_sys_nice=ep kwin_wayland without touching RPM binaries).
# - XWAYLAND_NO_GLAMOR intentionally omitted: hardware Xwayland Glamor + DRI3 + GLX 4.0 enabled!
KWIN_DRM_USE_MODIFIERS=0
KWIN_DISABLE_VULKAN=1
MESA_LOADER_DRIVER_OVERRIDE=zink
EOF
    chmod 644 "$F_ENV"
    install -d -m 755 "$(dirname "$F_DRIRC")"
    cat > "$F_DRIRC" << 'EOF'
<driconf>
    <device driver="loader" kernel_driver="hisi-dpu">
        <application name="Default">
            <option name="dri_driver" value="zink" />
        </application>
    </device>
</driconf>
EOF
    chmod 644 "$F_DRIRC"
    ldconfig
    command -v restorecon >/dev/null 2>&1 && restorecon /etc/ld.so.cache "$F_ENV" "$F_DRIRC" 2>/dev/null || true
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
    touch "$F_DEFAULT_ZINK"
    echo ""
    show_status
    echo ""
    echo "[zink-switch] Done! Pure Mesa Zink is now the permanent daily default."
    echo "[zink-switch] Instant rollback (even from Ctrl+Alt+F3 TTY):"
    echo "    sudo $REPO_DIR/scripts/switch_system_zink.sh restore"
    ;;
test)
    if [[ $EUID -ne 0 ]]; then
        echo "ERROR: Run with sudo: sudo $0 test [seconds]" >&2
        exit 1
    fi
    timeout_sec="${2:-300}"
    do_enable
    touch "$F_DEFAULT_ZINK"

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
rm -f "${F_DRIRC}" "${F_DEFAULT_ZINK}" "${WD_TMR}" /etc/systemd/system/timers.target.wants/maleoon-zink-watchdog.timer
/usr/sbin/ldconfig
command -v restorecon >/dev/null 2>&1 && restorecon /etc/ld.so.cache "${F_ENV}" 2>/dev/null || true
sync
/usr/bin/systemctl reboot --no-block
EOF
    chmod 755 "$WD_SCRIPT"

    cat > "$WD_TMR" << EOF
[Unit]
Description=Maleoon 910 Pure-Zink Auto-Rollback Watchdog Timer (${timeout_sec}s)

[Timer]
OnBootSec=${timeout_sec}s
AccuracySec=1s
Unit=maleoon-zink-watchdog-oneshot.service

[Install]
WantedBy=timers.target
EOF
    cat > /etc/systemd/system/maleoon-zink-watchdog-oneshot.service << EOF
[Unit]
Description=Maleoon 910 Pure-Zink Manual Test Auto-Rollback
DefaultDependencies=no
After=local-fs.target

[Service]
Type=oneshot
ExecStart=/usr/bin/bash ${WD_SCRIPT}
EOF
    chmod 644 "$WD_TMR" /etc/systemd/system/maleoon-zink-watchdog-oneshot.service
    systemctl daemon-reload
    systemctl enable maleoon-zink-watchdog.timer

    echo ""
    show_status
    echo ""
    echo "[zink-switch] SAFE TEST MODE ARMED (${timeout_sec}s boot watchdog)!"
    echo "[zink-switch] Once verified, run: sudo maleoon-zink-confirm"
    ;;
confirm)
    if [[ $EUID -ne 0 ]]; then
        echo "ERROR: Run with sudo: sudo $0 confirm" >&2
        exit 1
    fi
    disarm_watchdog
    rm -f /etc/systemd/system/maleoon-zink-watchdog-oneshot.service
    systemctl daemon-reload 2>/dev/null || true
    echo "[zink-switch] Auto-rollback watchdog disarmed (userspace + kernel soft_reboot = 0)."
    show_status
    ;;
restore)
    if [[ $EUID -ne 0 ]]; then
        echo "ERROR: Run with sudo: sudo $0 restore" >&2
        exit 1
    fi
    disarm_watchdog
    rm -f "$F_DEFAULT_ZINK" /etc/systemd/system/maleoon-zink-watchdog-oneshot.service
    systemctl daemon-reload 2>/dev/null || true
    rm -f "$F_DRIRC"
    for f in "$F_VK" "$F_EGL" "$F_GBM" "$F_ENV"; do
        base="$(basename "$f")"
        if [[ -f "$BACKUP_DIR/$base" ]]; then
            cp -a "$BACKUP_DIR/$base" "$f"
            echo "[zink-switch] Restored: $f"
        fi
    done
    ldconfig
    command -v restorecon >/dev/null 2>&1 && restorecon /etc/ld.so.cache "$F_ENV" 2>/dev/null || true
    echo ""
    show_status
    echo "[zink-switch] Restored maleoon910-wayland-compat cleanly. Reboot or re-login to take effect."
    ;;
*)
    echo "Usage: $0 {status|enable|test [seconds]|confirm|restore}" >&2
    exit 1
    ;;
esac

#!/usr/bin/env bash
# Userspace auto-rollback watchdog for GRUB pure-Mesa-Zink test boots.
# Runs ONLY when /run/maleoon-zink-watchdog-sec was created by maleoon-graphics-mode.service.
# Waits for the configured timeout; if /run/maleoon-zink-confirmed is created before
# expiry (via `sudo maleoon-zink-confirm` or `switch_system_zink.sh confirm`), exits
# cleanly and leaves the session running indefinitely. Otherwise restores compat hooks
# and performs a clean reboot back to the default GRUB entry.

set -u

RUN_WD_FILE="/run/maleoon-zink-watchdog-sec"
RUN_CONFIRM_FILE="/run/maleoon-zink-confirmed"
BACKUP_DIR="/var/lib/maleoon910-vkonvk-backup"
F_VK="/etc/vulkan/icd.d/maleoon_vulkan.json"
F_EGL="/usr/share/glvnd/egl_vendor.d/10_maleoon910.json"
F_GBM="/usr/lib64/gbm/hisi-dpu_gbm.so"
F_ENV="/etc/environment.d/90-kwin-hisi-drm.conf"

if [[ ! -r "$RUN_WD_FILE" ]]; then
    exit 0
fi

TIMEOUT_SEC="$(cat "$RUN_WD_FILE" 2>/dev/null || echo 300)"
if ! [[ "$TIMEOUT_SEC" =~ ^[0-9]+$ ]] || [[ "$TIMEOUT_SEC" -le 0 ]]; then
    exit 0
fi

log_msg() {
    echo "<4>maleoon-zink-watchdog: $*" > /dev/kmsg 2>/dev/null || true
    logger -t maleoon-zink-watchdog "$*" 2>/dev/null || true
}

START_UPTIME="$(awk '{print int($1)}' /proc/uptime 2>/dev/null || echo 0)"
DEADLINE=$((START_UPTIME + TIMEOUT_SEC))
# Cap total deadline relative to boot time so timeout reflects wall-clock since boot
if [[ "$TIMEOUT_SEC" -gt "$START_UPTIME" ]]; then
    DEADLINE="$TIMEOUT_SEC"
fi

log_msg "Armed: will auto-rollback and reboot at boot+${DEADLINE}s unless confirmed (run 'sudo maleoon-zink-confirm' to stay in Mesa Zink)"

while true; do
    if [[ -f "$RUN_CONFIRM_FILE" ]]; then
        [[ -w /sys/kernel/charlotte_deadman/soft_reboot ]] && echo 0 > /sys/kernel/charlotte_deadman/soft_reboot 2>/dev/null || true
        [[ -w /sys/kernel/charlotte_deadman/timeout ]]     && echo 0 > /sys/kernel/charlotte_deadman/timeout 2>/dev/null || true
        log_msg "Confirmed by user; watchdog disarmed cleanly."
        exit 0
    fi

    NOW="$(awk '{print int($1)}' /proc/uptime 2>/dev/null || echo 0)"
    if [[ "$NOW" -ge "$DEADLINE" ]]; then
        break
    fi
    sleep 2
done

log_msg "Unconfirmed after ${DEADLINE}s; restoring maleoon910-wayland-compat and rebooting cleanly!"
cp -a "${BACKUP_DIR}/maleoon_vulkan.json" "${F_VK}" 2>/dev/null || true
cp -a "${BACKUP_DIR}/10_maleoon910.json" "${F_EGL}" 2>/dev/null || true
cp -a "${BACKUP_DIR}/hisi-dpu_gbm.so" "${F_GBM}" 2>/dev/null || true
cp -a "${BACKUP_DIR}/90-kwin-hisi-drm.conf" "${F_ENV}" 2>/dev/null || true
rm -f /etc/maleoon910-zink-default "$RUN_WD_FILE"
/usr/sbin/ldconfig 2>/dev/null || true
command -v restorecon >/dev/null 2>&1 && restorecon /etc/ld.so.cache "$F_ENV" 2>/dev/null || true
sync
[[ -w /sys/kernel/charlotte_deadman/soft_reboot ]] && echo 0 > /sys/kernel/charlotte_deadman/soft_reboot 2>/dev/null || true
[[ -w /sys/kernel/charlotte_deadman/timeout ]]     && echo 0 > /sys/kernel/charlotte_deadman/timeout 2>/dev/null || true
/usr/bin/systemctl reboot --no-block
exit 0

#!/usr/bin/env bash
# Early-boot Maleoon 910 graphics mode switcher driven by GRUB kernel cmdline.
#
# Kernel cmdline parameters:
#   maleoon.mode=zink             Boot this session in pure upstream Mesa Zink
#                                 (masks maleoon910-wayland-compat hooks).
#   maleoon.zink_watchdog=<sec>   Auto-rollback timeout in seconds (default 300;
#                                 0 disables watchdog). Arms both userspace clean
#                                 reboot at <sec>s and kernel charlotte_deadman
#                                 soft_reboot safety net at <sec>+20s.
#
# On normal boots without maleoon.mode=zink (unless /etc/maleoon910-zink-default
# is explicitly set), automatically ensures maleoon910-wayland-compat is restored
# before plasmalogin/display-manager starts.

set -u

BACKUP_DIR="/var/lib/maleoon910-vkonvk-backup"
F_VK="/etc/vulkan/icd.d/maleoon_vulkan.json"
F_EGL="/usr/share/glvnd/egl_vendor.d/10_maleoon910.json"
F_GBM="/usr/lib64/gbm/hisi-dpu_gbm.so"
F_ENV="/etc/environment.d/90-kwin-hisi-drm.conf"
F_OUR_ICD="/usr/share/vulkan/icd.d/maleoon910_vkonvk_icd.json"
F_DEFAULT_ZINK="/etc/maleoon910-zink-default"
RUN_WD_FILE="/run/maleoon-zink-watchdog-sec"
RUN_MODE_FILE="/run/maleoon-graphics-mode"

log_msg() {
    echo "<6>maleoon-graphics-mode: $*" > /dev/kmsg 2>/dev/null || true
    echo "maleoon-graphics-mode: $*"
}

seed_backup() {
    install -d -m 755 "$BACKUP_DIR"
    for f in "$F_VK" "$F_EGL" "$F_GBM" "$F_ENV"; do
        local base
        base="$(basename "$f")"
        if [[ -f "$f" && ! -f "$BACKUP_DIR/$base" ]]; then
            # Never overwrite backup with a generated pure-Zink env file
            if [[ "$f" == "$F_ENV" ]] && grep -q "pure upstream Mesa Zink" "$f" 2>/dev/null; then
                continue
            fi
            cp -a "$f" "$BACKUP_DIR/$base"
        fi
    done
}

apply_pure_zink() {
    local changed=0
    seed_backup

    if [[ ! -f "$F_OUR_ICD" ]]; then
        log_msg "ERROR: $F_OUR_ICD missing; refusing to mask compat stack"
        return 1
    fi

    for f in "$F_VK" "$F_EGL" "$F_GBM"; do
        if [[ -f "$f" ]]; then
            rm -f "$f"
            changed=1
        fi
    done

    if ! grep -q "pure upstream Mesa Zink" "$F_ENV" 2>/dev/null || \
       ! grep -q "^MESA_LOADER_DRIVER_OVERRIDE=zink$" "$F_ENV" 2>/dev/null || \
       grep -q "stays on kmsro" "$F_ENV" 2>/dev/null; then
        cat > "$F_ENV" << 'EOF'
# Kirin 9000C (Maleoon 910 / charlotte-dpu) pure upstream Mesa Zink session defaults.
# Managed by maleoon-graphics-mode / switch_system_zink.sh.
# - KWIN_DRM_USE_MODIFIERS=0: use linear scanout BOs on charlotte-dpu
# - KWIN_DISABLE_VULKAN=1: use KWin's mature OpenGL/Zink compositor backend
# - MESA_LOADER_DRIVER_OVERRIDE=zink: bypasses Mesa kmsro/renderonly on BOTH
#   renderD128 clients (avoiding CREATE_DUMB EACCES and renderonly_scanout_destroy
#   DESTROY_DUMB EACCES GEM handle leak) and kwin_wayland (CMA scanout backed by
#   maleoon910-vkonvk's maleoon_try_alloc_cma_scanout).
# - XWAYLAND_NO_GLAMOR intentionally omitted: hardware Xwayland Glamor + DRI3 + GLX 4.0 enabled!
KWIN_DRM_USE_MODIFIERS=0
KWIN_DISABLE_VULKAN=1
MESA_LOADER_DRIVER_OVERRIDE=zink
EOF
        chmod 644 "$F_ENV"
        changed=1
    fi

    # Upstream Mesa 26.3.2 kmsro/renderonly leaks 100% of imported Wayland DMA-BUFs
    # on /dev/dri/renderD128 (renderonly_scanout_destroy calls DESTROY_DUMB -> EACCES).
    # Removing cap_sys_nice lets kwin_wayland honor MESA_LOADER_DRIVER_OVERRIDE=zink
    # via secure_getenv() and bypass kmsro completely (zero leak).
    if [[ -x /usr/bin/kwin_wayland ]] && command -v getcap >/dev/null 2>&1 && command -v setcap >/dev/null 2>&1; then
        if getcap /usr/bin/kwin_wayland 2>/dev/null | grep -q "cap_sys_nice"; then
            setcap -r /usr/bin/kwin_wayland 2>/dev/null || true
            log_msg "Cleared cap_sys_nice on /usr/bin/kwin_wayland so pure Zink bypasses kmsro renderD128 leak"
            changed=1
        fi
    fi

    if [[ "$changed" == "1" ]]; then
        /usr/sbin/ldconfig 2>/dev/null || true
        command -v restorecon >/dev/null 2>&1 && restorecon /etc/ld.so.cache "$F_ENV" 2>/dev/null || true
    fi
    return 0
}

apply_compat_layer() {
    local changed=0
    for f in "$F_VK" "$F_EGL" "$F_GBM"; do
        local base
        base="$(basename "$f")"
        if [[ ! -f "$f" && -f "$BACKUP_DIR/$base" ]]; then
            cp -a "$BACKUP_DIR/$base" "$f"
            changed=1
        fi
    done

    if [[ -f "$BACKUP_DIR/90-kwin-hisi-drm.conf" ]]; then
        if [[ ! -f "$F_ENV" ]] || grep -q "pure upstream Mesa Zink" "$F_ENV" 2>/dev/null; then
            cp -a "$BACKUP_DIR/90-kwin-hisi-drm.conf" "$F_ENV"
            changed=1
        fi
    fi

    if [[ -x /usr/bin/kwin_wayland ]] && command -v getcap >/dev/null 2>&1 && command -v setcap >/dev/null 2>&1; then
        if ! getcap /usr/bin/kwin_wayland 2>/dev/null | grep -q "cap_sys_nice"; then
            setcap cap_sys_nice=ep /usr/bin/kwin_wayland 2>/dev/null || true
            changed=1
        fi
    fi

    if [[ "$changed" == "1" ]]; then
        /usr/sbin/ldconfig 2>/dev/null || true
        command -v restorecon >/dev/null 2>&1 && restorecon /etc/ld.so.cache "$F_ENV" 2>/dev/null || true
        log_msg "Restored maleoon910-wayland-compat stack for daily boot"
    fi
}

CMDLINE="$(cat /proc/cmdline 2>/dev/null || true)"
rm -f "$RUN_WD_FILE" /run/maleoon-zink-confirmed

if echo " $CMDLINE " | grep -q " maleoon.mode=zink "; then
    if apply_pure_zink; then
        echo "zink-grub-test" > "$RUN_MODE_FILE"
        WD_SEC=300
        for tok in $CMDLINE; do
            case "$tok" in
                maleoon.zink_watchdog=*)
                    val="${tok#maleoon.zink_watchdog=}"
                    if [[ "$val" =~ ^[0-9]+$ ]]; then
                        WD_SEC="$val"
                    fi
                    ;;
            esac
        done

        if [[ "$WD_SEC" -gt 0 && ! -f /etc/maleoon910-zink-no-watchdog ]]; then
            echo "$WD_SEC" > "$RUN_WD_FILE"
            KERN_SEC=$((WD_SEC + 20))
            if [[ -w /sys/kernel/charlotte_deadman/soft_reboot ]]; then
                echo "$KERN_SEC" > /sys/kernel/charlotte_deadman/soft_reboot 2>/dev/null || true
            fi
            log_msg "Active mode: PURE MESA ZINK (auto-rollback armed: userspace=${WD_SEC}s, kernel soft_reboot=${KERN_SEC}s; run 'sudo maleoon-zink-confirm' to disarm)"
        else
            log_msg "Active mode: PURE MESA ZINK (watchdog disabled)"
        fi
    else
        echo "compat-fallback" > "$RUN_MODE_FILE"
        apply_compat_layer
    fi
elif [[ -f "$F_DEFAULT_ZINK" ]]; then
    if apply_pure_zink; then
        echo "zink-default" > "$RUN_MODE_FILE"
        log_msg "Active mode: PURE MESA ZINK (permanent default via $F_DEFAULT_ZINK)"
    fi
else
    echo "compat-daily" > "$RUN_MODE_FILE"
    apply_compat_layer
fi

exit 0

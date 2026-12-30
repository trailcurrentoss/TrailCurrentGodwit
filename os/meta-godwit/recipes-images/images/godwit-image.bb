SUMMARY = "Godwit head unit image"
DESCRIPTION = "AGL minimal image with the Godwit HMI drawing straight to the \
display through eglfs/KMS. No Wayland compositor, so the HMI is the first \
thing on screen."
LICENSE = "MIT"

require recipes-platform/images/agl-image-minimal.bb

# One image per display, named after the board and the display. scripts/setup.sh
# --display sets it (meta-godwit's layer.conf explains the values).
IMAGE_MACHINE_SUFFIX = "-${GODWIT_BOARD}-${GODWIT_DISPLAY}"
# Keep the images of a board's other displays in the deploy folder. BitBake lists
# the files a recipe deploys, and deletes them all when the recipe is built again
# with other settings. So a finished image is taken off that list, and each build
# deletes only the last image of its own display.
python godwit_image_clear_last() {
    import glob
    deploy = d.getVar('DEPLOY_DIR_IMAGE')
    old = glob.glob(d.expand('${DEPLOY_DIR_IMAGE}/${IMAGE_BASENAME}${IMAGE_MACHINE_SUFFIX}.*'))
    # and what has one name for every display: the drive layout (.wks)
    old += [os.path.join(deploy, f) for f in os.listdir(d.getVar('IMGDEPLOYDIR'))
            if f.startswith(d.getVar('IMAGE_BASENAME') + '-')]
    for f in old:
        bb.utils.remove(f)
}
python godwit_image_keep() {
    m = d.expand('${SSTATE_MANIFESTS}/manifest-${MACHINE_ARCH}-${PN}.image_complete')
    if not os.path.exists(m):
        bb.fatal('%s not found: the next build would delete this image' % m)
    bb.utils.remove(m)
}
python () {
    # After the class's own functions, which write the list
    d.appendVarFlag('do_image_complete', 'prefuncs', ' godwit_image_clear_last')
    d.appendVarFlag('do_image_complete', 'postfuncs', ' godwit_image_keep')
}
python () {
    display = d.getVar('GODWIT_DISPLAY')
    if display not in d.getVar('GODWIT_DISPLAYS').split():
        raise bb.parse.SkipRecipe('GODWIT_DISPLAY is "%s"; choose a display with '
            'scripts/setup.sh --board BOARD --display DISPLAY (%s)'
            % (display, ', '.join(d.getVar('GODWIT_DISPLAYS').split())))
}

# Every package's license text and the package/license manifest, under
# /usr/share/common-licenses; Settings > System > About & Legal points there
COPY_LIC_MANIFEST = "1"
COPY_LIC_DIRS = "1"

# What sets up the drive. godwit-growroot gives a board one big root partition.
# A board with godwit-storage boots it (init= in its wks) and gets separate
# partitions for the system, personal data and maps, and a real factory reset.
GODWIT_STORAGE ?= "godwit-growroot"

# With godwit-storage the root partition is read only, and needs no check
ROOTFS_POSTPROCESS_COMMAND:append = "${@' godwit_readonly_root;' if d.getVar('GODWIT_STORAGE') == 'godwit-storage' else ''}"
godwit_readonly_root() {
    sed -i -E 's#^(/dev/root[[:space:]]+/[[:space:]]+[^[:space:]]+[[:space:]]+)[^[:space:]]+[[:space:]]+[0-9]+[[:space:]]+[0-9]+#\1ro,noatime 0 0#' ${IMAGE_ROOTFS}${sysconfdir}/fstab
    grep -Eq '^/dev/root[[:space:]]+/[[:space:]].*ro,noatime' ${IMAGE_ROOTFS}${sysconfdir}/fstab

    # AGL's systemd-selinux-relabel labels the files systemd generates in
    # /etc, then disables itself, which makes systemd reload every unit. With
    # /etc rebuilt in memory on each boot, the disable never sticks: it ran on
    # every boot and the reload held up start-up, the HMI included, by about
    # 2 s. Keep the labelling, drop the disable.
    relabel=${IMAGE_ROOTFS}${systemd_system_unitdir}/systemd-selinux-relabel.service
    if [ -f "$relabel" ]; then
        install -d "$relabel.d"
        printf '%s\n' '[Service]' 'ExecStart=' \
            'ExecStart=/usr/sbin/restorecon -FRi /etc/systemd /etc/machine-id' \
            > "$relabel.d/godwit-readonly-root.conf"
    fi

    # systemd rebuilds the linker cache (ldconfig) and the journal catalog
    # when /etc or /var is older than /usr, which it reads from /etc/.updated
    # and /var/.updated (ConditionNeedsUpdate). The image had neither, so
    # with /etc and /var rebuilt in memory both ran on every boot, about
    # 2.7 s each while the HMI was starting, and their work was thrown away
    # at power-off. The image is complete as built: mark both up to date
    # with /usr, as systemd-update-done does. TIMESTAMP_NSEC is what systemd
    # compares when the seconds match, which they do once the image's times
    # are clamped to SOURCE_DATE_EPOCH. godwit-deploy reruns ldconfig on the
    # drive itself.
    usr_ns=$(date -r ${IMAGE_ROOTFS}${prefix} +%s%N)
    for dir in ${sysconfdir} ${localstatedir}; do
        printf '%s\n' '# Written by godwit-image.bb (godwit_readonly_root) in place of' \
            '# systemd-update-done: this image is complete as built.' \
            "TIMESTAMP_NSEC=$usr_ns" > ${IMAGE_ROOTFS}$dir/.updated
        touch -r ${IMAGE_ROOTFS}${prefix} ${IMAGE_ROOTFS}$dir/.updated
    done
}

# EGL and GBM arrive through Qt's library dependencies; the GPU driver
# itself (freedreno, v3d) is a Mesa plugin, so it is named here.
IMAGE_INSTALL:append = " \
    godwit-hmi \
    ${GODWIT_STORAGE} \
    photon \
    i2c-tools \
    mesa-megadriver \
"

# Audio: AGL's system-wide PipeWire, as its demo images have it. Its
# Bluetooth WirePlumber instance carries phone calls (HFP, through oFono) and
# phone music (A2DP) to the speakers and microphone. Not on the boot path:
# PipeWire starts after the HMI.
IMAGE_INSTALL:append = " \
    packagegroup-pipewire \
    wireplumber-config-agl \
    wireplumber-policy-config-agl \
    ${@bb.utils.contains('DISTRO_FEATURES', 'agl-devel', 'packagegroup-pipewire-tools alsa-utils', '', d)} \
"

# The kernel shows the logo until the HMI starts, so no login prompt on the
# screen
IMAGE_INSTALL:append = " godwit-console"

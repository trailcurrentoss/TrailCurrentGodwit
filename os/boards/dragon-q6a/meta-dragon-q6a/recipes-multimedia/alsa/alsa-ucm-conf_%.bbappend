FILESEXTRAPATHS:prepend := "${THISDIR}/files:"

SRC_URI:append:dragon-q6a = " file://0001-ucm2-codecs-wcd938x-Use-CLS_H_LOHIFI.patch"

# With the board's SMBIOS data the card's long name is
# RadxaComputerCo.Ltd.-RadxaDragonQ6A-1.0; upstream maps it in d92d8fe9afcd
do_install:append:dragon-q6a() {
    ln -sf QCS6490-Radxa-Dragon-Q6A.conf \
        ${D}${datadir}/alsa/ucm2/conf.d/qcs6490/RadxaComputerCo.Ltd.-RadxaDragonQ6A-1.0.conf

    # The card's BootSequence sets the headphone amplifiers to 2 (-27 dB). It
    # runs after 70-godwit-audio.rules, so the 3.5 mm output to the vehicle's
    # amplifier stays quiet at full volume. Boot them at 20 (0 dB) instead,
    # the same level the rule sets; +6 dB (24) clips speech.
    conf=${D}${datadir}/alsa/ucm2/Qualcomm/qcs6490/QCS6490-Radxa-Dragon-Q6A/QCS6490-Radxa-Dragon-Q6A.conf
    sed -i -e "s/\(name='HPH[LR] Volume'\) 2\"/\1 20\"/" $conf
    [ $(grep -c "name='HPH[LR] Volume' 20\"" $conf) -eq 2 ] || \
        bbfatal "HPHL/HPHR boot volume not found in $conf"
}

for a cleanbuild:
    cmake -B build -S .
    cmake --build build

translate .elf to .hex:
    arm-none-eabi-objcopy -O ihex build/app.elf build/app.hex

merge with reset pin hex and unprotect file
-> if you set any register in uicr then protection is re-enabled
    mergehex -m build/app.hex uicr_reset_p021_unprotect.hex -o build/app_with_uicr.hex

program device:
    nrfutil device program --firmware build/app.hex

// write to reset pin address to set reset pin
//     nrfutil device write --address 0x10001200 --value 0x15
//     nrfutil device write --address 0x10001204 --value 0x15
//     nrfutil device write --address 0x10001208 --value 0xffffffff

this will lock the device (as you program uicr area for reset pin). to reprogram you must use
    nrfutil device recover

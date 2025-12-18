cmake_minimum_required(VERSION 3.20.0)
project(nrf52_baremetal C ASM)

# -------- Toolchain --------
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR cortex-m4)

set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)

# -------- CPU flags --------
set(COMMON_FLAGS
    -mcpu=cortex-m4
    -mthumb
    -mfloat-abi=soft
    -ffunction-sections
    -fdata-sections
)

add_compile_options(${COMMON_FLAGS})
add_link_options(
    ${COMMON_FLAGS}
    -T${CMAKE_SOURCE_DIR}/linker_nrf52805.ld
    -Wl,--gc-sections
    -nostartfiles
)


# -------- NCS paths --------
# Set this in your shell:
# export NCS_ROOT=~/ncs
set(NCS_ROOT /home/ryan/ncs/v3.0.2)
set(NRFX_PATH /home/ryan/ncs/v3.0.2/modules/hal/nordic/nrfx)

include_directories(
    ${CMAKE_SOURCE_DIR}

    ${NCS_ROOT}/modules/hal/cmsis/CMSIS/Core/Include
    ${NRFX_PATH}
    ${NRFX_PATH}/mdk
    ${NRFX_PATH}/drivers/include
    ${NRFX_PATH}/hal
)


set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# -------- Target --------
add_executable(app.elf
    src/startup_nrf52805.S
    src/main.c
)
target_compile_definitions(app.elf PRIVATE
    NRFX_CONFIG_FILE
)
target_sources(app.elf PRIVATE
    ${NRFX_PATH}/drivers/src/nrfx_timer.c
)
    
# -------- HEX + Flash --------
add_custom_target(flash
    COMMAND arm-none-eabi-objcopy -O ihex app.elf app.hex
    COMMAND nrfjprog --family nRF52 --program app.hex --eraseall --reset
    DEPENDS app.elf
)



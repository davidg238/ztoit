# Nordic's modem library on Zephyr 4.5 (#76): its glue compiled by path from
# $NCS_DIR, its binary library linked. Neither repository is a Zephyr module here.
set(GLUE $ENV{NCS_DIR}/nrf/lib/nrf_modem_lib)
set(MODEM $ENV{NCS_DIR}/nrfxlib/nrf_modem)
if(NOT EXISTS ${GLUE}/nrf_modem_lib.c OR NOT EXISTS ${MODEM}/include/nrf_modem.h)
  message(FATAL_ERROR "No Nordic modem library in NCS_DIR ('$ENV{NCS_DIR}'): source ztoit's env.sh, then run tools/fetch-ncs.sh (#76)")
endif()

zephyr_library_named(ztoit_modem_glue)
zephyr_library_sources(${GLUE}/nrf_modem_lib.c ${GLUE}/nrf_modem_os.c ${GLUE}/nrf9x_sockets.c
  ${GLUE}/fault.c ${GLUE}/sanity.c ${MODEM}/shmem.c)
zephyr_library_include_directories(${CMAKE_CURRENT_SOURCE_DIR} ${ZEPHYR_BASE}/subsys/net/lib/sockets)
# Zephyr 4.5's name for this is SOC_SERIES_NRF91; the old one is deprecated there.
zephyr_library_compile_definitions(CONFIG_SOC_SERIES_NRF91X=1)
zephyr_library_compile_options("SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/socket_ncs.h")
zephyr_include_directories(${MODEM}/include $ENV{NCS_DIR}/nrf/include)
zephyr_linker_sources(RODATA ${GLUE}/nrf_modem_lib.ld)

# The VM is built soft-float; the two ABIs do not link.
if(CONFIG_FP_HARDABI)
  zephyr_library_import(modem ${MODEM}/lib/cellular/nrf9160/hard-float/libmodem.a)
else()
  zephyr_library_import(modem ${MODEM}/lib/cellular/nrf9160/soft-float/libmodem.a)
endif()

zephyr_library_named(ztoit_lte)
zephyr_library_sources(lte_link.c)
zephyr_include_directories(${CMAKE_CURRENT_SOURCE_DIR})  # the VM calls lte_link.h

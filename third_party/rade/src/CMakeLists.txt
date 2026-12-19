include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# NereusSDR vendored patch: gate libm linking on non-Windows. MSVC has
# no separate `m.lib` (math functions live in the default CRT); CMake
# resolves `target_link_libraries(... m)` to `m.lib` on Windows and
# fails with LNK1181: cannot open input file 'm.lib'. Use a generator
# expression so Linux/macOS keep the explicit libm link unchanged and
# Windows drops it.
set(RADE_LIBM $<$<NOT:$<PLATFORM_ID:Windows>>:m>)

# LPCNet feature extraction tool
add_executable(lpcnet_demo lpcnet_demo.c)
target_link_libraries(lpcnet_demo opus ${RADE_LIBM})

# OSCE in the speech API uses the SILK resampler declarations.
set_source_files_properties(rade_speech.c rade_speech_test.c PROPERTIES
    INCLUDE_DIRECTORIES "${SOURCE_DIR}/silk")

# DSP source files
set(RADE_DSP_SOURCES
    rade_dsp.c
    rade_ofdm.c
    rade_bpf.c
    rade_acq.c
    rade_tx.c
    rade_rx.c
)

# RADE library (Python-free)
add_library(rade SHARED
    rade_api.c
    rade_speech.c
    rade_enc_v2.c
    rade_dec_v2.c
    rade_sync.c
    rade_enc_v2_data.c
    rade_dec_v2_data.c
    rade_sync_data.c
    rade_v2_ofdm.c
    rade_tx_v2.c
    rade_rx_v2.c
    rade_enc.c
    rade_dec.c
    rade_enc_data.c
    rade_dec_data.c
    ${RADE_DSP_SOURCES}
)
target_link_libraries(rade opus ${RADE_LIBM})
target_compile_definitions(rade PRIVATE -DIS_BUILDING_RADE_API=1 -DRADE_PYTHON_FREE=1)

set_target_properties(rade PROPERTIES
    VERSION 0.1
    SOVERSION 0.1
    PUBLIC_HEADER "rade_api.h;rade_speech.h"
)

if(NOT WIN32)

# Standalone transmitter
add_executable(radae_tx radae_tx_nopy.c)
target_link_libraries(radae_tx rade opus m)

# Standalone receiver
add_executable(radae_rx radae_rx_nopy.c)
target_link_libraries(radae_rx rade opus m)

# Utility: convert real baseband to complex IQ
add_executable(real2iq real2iq.c)
target_link_libraries(real2iq m)

# WAV demodulator: WAV in → demod → WAV out
add_executable(rade_demod_wav rade_demod_wav.c)
target_link_libraries(rade_demod_wav rade opus m)

# WAV modulator: WAV in → features → RADE encode → OFDM mod → WAV out
add_executable(rade_modulate_wav rade_modulate_wav.c)
target_link_libraries(rade_modulate_wav rade opus m)

# BPF test tool
add_executable(rade_bpf_test rade_bpf_test.c kiss_fft.c kiss_fftr.c)
target_link_libraries(rade_bpf_test rade opus m)

# BER test tool: QPSK symbol BER test for modem equalisation code
add_executable(rade_ber_test rade_ber_test.c)
target_link_libraries(rade_ber_test rade m)

# Callsign round-trip test: set callsign → EOO TX → OFDM demod → decode
# NereusSDR vendored patch: rade_callsign_test is not built. It calls
# rade_tx_set_eoo_callsign / rade_rx_get_eoo_callsign, which radae_nopy had
# and rade_c aae32b9 does not, so it no longer compiles against rade_api.h.
# The source file stays in place; rade_v1_text_test below is upstream's
# current V1 text check.
# add_executable(rade_callsign_test rade_callsign_test.c)
# target_link_libraries(rade_callsign_test rade m)

# Current upstream V1/V2 IQ tools and WAV/text tools; keep the previous V1 tool names available.
add_executable(rade_speech_test EXCLUDE_FROM_ALL rade_speech_test.c)
target_link_libraries(rade_speech_test rade opus ${RADE_LIBM})
add_executable(rade_tx_iq rade_tx_iq.c)
target_link_libraries(rade_tx_iq rade opus ${RADE_LIBM})
add_executable(rade_rx_iq rade_rx_iq.c)
target_link_libraries(rade_rx_iq rade opus ${RADE_LIBM})
add_executable(rade_tx_wav rade_tx_wav.c)
target_link_libraries(rade_tx_wav rade opus ${RADE_LIBM})
add_executable(rade_rx_wav rade_rx_wav.c)
target_link_libraries(rade_rx_wav rade opus ${RADE_LIBM})
add_executable(rade_v2_text_test rade_v2_text_test.c)
target_link_libraries(rade_v2_text_test rade opus ${RADE_LIBM})
add_executable(rade_v1_text_test rade_v1_text_test.c)
target_link_libraries(rade_v1_text_test rade ${RADE_LIBM})

endif(NOT WIN32)

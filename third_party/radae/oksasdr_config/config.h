/* OksaSDR: rade_c v2.0.0's sources include "config.h" unconditionally, which
   rade_c's own build takes from Opus's autotools build tree. Our Opus is built
   with CMake (third_party/radae/cmake/BuildOpus.cmake), which writes no
   config.h, so this empty one stands in: Opus's headers then take their
   generic C paths (no run-time CPU dispatch), as the RADE V1 sources here did
   before (theirs included config.h only #ifdef HAVE_CONFIG_H). */

/* OksaSDR, roadmap 585: speech to text and text to English, one static library (third_party/speech).
 * The recogniser's own interface is tinyasr.h, the language finder's tinylid.h; the translator's is below. */
#ifndef OKSASPEECH_H
#define OKSASPEECH_H

#include "../tinyasr/include/tinyasr.h"
#include "../tinyasr/include/tinylid.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct oksa_mt oksa_mt;

/* One direction, from an unpacked model and its vocabularies (trg NULL: one vocabulary for both sides). NULL with the
 * reason in err when the files are missing or damaged. */
oksa_mt* oksa_mt_load(const char* model, const char* src, const char* trg, char* err, size_t err_len);
void oksa_mt_free(oksa_mt* t);

/* The text in English (UTF-8), or NULL; to be given back with oksa_mt_text_free. */
char* oksa_mt_translate(const oksa_mt* t, const char* text);
void oksa_mt_text_free(char* text);

/* The arithmetic in use: "avx2", "ssse3", "i8mm+neon64" or "neon64". */
const char* oksa_mt_kernel(void);

#ifdef __cplusplus
}
#endif

#endif

// OksaSDR: the globals JS8Call's decoder expects (dec_data, specData,
// fftw_mutex) and its logging category; one JS8 decoder per app.
#include "commons.h"

#include <QLoggingCategory>
#include <mutex>

struct dec_data dec_data;
struct specData specData;
std::mutex fftw_mutex;

Q_LOGGING_CATEGORY(decoder_js8, "decoder.js8", QtWarningMsg)

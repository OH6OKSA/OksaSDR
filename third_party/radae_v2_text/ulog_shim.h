// OksaSDR: stands in for freedv-backend's microlog header (util/logging/ulog.h)
// in the RADE V2 text channel, whose few log_debug / log_info lines are
// diagnostics only. They compile to nothing here.
#ifndef RADE_V2_TEXT_ULOG_SHIM_H
#define RADE_V2_TEXT_ULOG_SHIM_H
#define log_trace(...) ((void)0)
#define log_debug(...) ((void)0)
#define log_info(...)  ((void)0)
#define log_warn(...)  ((void)0)
#define log_error(...) ((void)0)
#define log_fatal(...) ((void)0)
#endif

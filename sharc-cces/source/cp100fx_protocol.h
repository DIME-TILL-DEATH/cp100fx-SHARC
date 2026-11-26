#ifndef CP100FX_PROTOCOL_H
#define CP100FX_PROTOCOL_H

enum
{
	CP100FX_STARTUP_DATA = 0,
	CP100FX_STARTUP_COMPLETE = 1,
	CP100FX_STARTUP_WARNING = 2,

	CP100FX_RUNTIME_IGNORED = 0,
	CP100FX_RUNTIME_PARAMETER = 1,
	CP100FX_RUNTIME_BULK_CANDIDATE = 2,
	CP100FX_RUNTIME_BULK_DATA = 3,
	CP100FX_RUNTIME_BULK_COMPLETE = 4,
	CP100FX_RUNTIME_ERROR = -1,

	CP100FX_RUNTIME_END_OK = 0,
	CP100FX_RUNTIME_END_TRUNCATED = -1
};

void cp100fx_startup_begin(void);
int cp100fx_startup_accept_pair(unsigned int word0, unsigned int word1);

void cp100fx_runtime_begin(void);
int cp100fx_runtime_accept_pair(unsigned int word0, unsigned int word1);
int cp100fx_runtime_is_bulk_active(void);
int cp100fx_runtime_end(void);

#endif

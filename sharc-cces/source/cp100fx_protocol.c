#include "cp100fx_protocol.h"
#include "cp100fx_audio.h"

#define SPI_WORD_MASK 0x0000ffffu
#define DSP_ADDRESS_CAB_DATA_PRIMARY 2u
#define DSP_ADDRESS_CAB_DATA_SECONDARY 18u
#define DSP_STARTUP_END_MARKER 100u
#define DSP_PRESET_MAX 98u

#define CAB_SAMPLES 4096u
#define MODULE_BYTES 512u
#define STARTUP_PAYLOAD_PAIRS (CAB_SAMPLES + CAB_SAMPLES + MODULE_BYTES)
#define RUNTIME_PRIMARY_PAYLOAD_PAIRS (CAB_SAMPLES + MODULE_BYTES)
#define RUNTIME_SECONDARY_PAYLOAD_PAIRS CAB_SAMPLES

enum
{
	STARTUP_HEADER,
	STARTUP_PAYLOAD,
	STARTUP_DONE
};

enum
{
	RUNTIME_FIRST_PAIR,
	RUNTIME_BULK_CANDIDATE,
	RUNTIME_BULK,
	RUNTIME_BULK_DONE
};

static int startup_state;
static unsigned int startup_pairs_remaining;
static unsigned int startup_last_preset;
static int startup_has_last_preset;

static int runtime_state;
static unsigned int runtime_bulk_remaining;
static unsigned int runtime_candidate_module;

void cp100fx_startup_begin(void)
{
	startup_state = STARTUP_HEADER;
	startup_pairs_remaining = 0u;
	startup_last_preset = 0u;
	startup_has_last_preset = 0;
}

int cp100fx_startup_accept_pair(unsigned int word0, unsigned int word1)
{
	word0 &= SPI_WORD_MASK;
	word1 &= SPI_WORD_MASK;

	if (startup_state == STARTUP_DONE)
		return CP100FX_STARTUP_COMPLETE;

	if (startup_state == STARTUP_HEADER)
	{
		if (word0 == DSP_STARTUP_END_MARKER &&
				word1 == DSP_STARTUP_END_MARKER)
		{
			startup_state = STARTUP_DONE;
			return CP100FX_STARTUP_COMPLETE;
		}

		if (word0 != word1 || word0 > DSP_PRESET_MAX)
		{
			startup_pairs_remaining = STARTUP_PAYLOAD_PAIRS;
			startup_state = STARTUP_PAYLOAD;
			return CP100FX_STARTUP_WARNING;
		}

		if (startup_has_last_preset && word0 <= startup_last_preset)
		{
			startup_pairs_remaining = STARTUP_PAYLOAD_PAIRS;
			startup_state = STARTUP_PAYLOAD;
			return CP100FX_STARTUP_WARNING;
		}

		startup_last_preset = word0;
		startup_has_last_preset = 1;
		startup_pairs_remaining = STARTUP_PAYLOAD_PAIRS;
		startup_state = STARTUP_PAYLOAD;
		return CP100FX_STARTUP_DATA;
	}

	if (startup_state != STARTUP_PAYLOAD || startup_pairs_remaining == 0u)
		return CP100FX_STARTUP_WARNING;

	--startup_pairs_remaining;
	if (startup_pairs_remaining == 0u)
		startup_state = STARTUP_HEADER;
	return CP100FX_STARTUP_DATA;
}

void cp100fx_runtime_begin(void)
{
	runtime_state = RUNTIME_FIRST_PAIR;
	runtime_bulk_remaining = 0u;
	runtime_candidate_module = 0u;
}

int cp100fx_runtime_accept_pair(unsigned int word0, unsigned int word1)
{
	word0 &= SPI_WORD_MASK;
	word1 &= SPI_WORD_MASK;

	if (runtime_state == RUNTIME_BULK_CANDIDATE)
	{
		runtime_bulk_remaining = (runtime_candidate_module ==
				DSP_ADDRESS_CAB_DATA_PRIMARY)
				? RUNTIME_PRIMARY_PAYLOAD_PAIRS
				: RUNTIME_SECONDARY_PAYLOAD_PAIRS;
		runtime_state = RUNTIME_BULK;
	}
	else if (runtime_state == RUNTIME_FIRST_PAIR)
	{
		if (word1 == DSP_ADDRESS_CAB_DATA_PRIMARY ||
				word1 == DSP_ADDRESS_CAB_DATA_SECONDARY)
		{
			runtime_candidate_module = word1;
			runtime_state = RUNTIME_BULK_CANDIDATE;
			return CP100FX_RUNTIME_BULK_CANDIDATE;
		}

		if (cp100fx_handle_parameter(word0, word1))
			return CP100FX_RUNTIME_PARAMETER;
		return CP100FX_RUNTIME_IGNORED;
	}
	else if (runtime_state == RUNTIME_BULK_DONE)
	{
		return CP100FX_RUNTIME_ERROR;
	}

	if (runtime_bulk_remaining == 0u)
		return CP100FX_RUNTIME_ERROR;

	--runtime_bulk_remaining;
	if (runtime_bulk_remaining == 0u)
	{
		runtime_state = RUNTIME_BULK_DONE;
		return CP100FX_RUNTIME_BULK_COMPLETE;
	}
	return CP100FX_RUNTIME_BULK_DATA;
}

int cp100fx_runtime_is_bulk_active(void)
{
	return runtime_state == RUNTIME_BULK_CANDIDATE ||
			runtime_state == RUNTIME_BULK;
}

int cp100fx_runtime_end(void)
{
	int result = CP100FX_RUNTIME_END_OK;

	if (runtime_state == RUNTIME_BULK_CANDIDATE ||
			(runtime_state == RUNTIME_BULK && runtime_bulk_remaining != 0u))
		result = CP100FX_RUNTIME_END_TRUNCATED;

	cp100fx_runtime_begin();
	return result;
}

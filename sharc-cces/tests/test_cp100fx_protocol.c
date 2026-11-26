#include <assert.h>

#include "../source/cp100fx_audio.h"
#include "../source/cp100fx_protocol.h"

#define STARTUP_PAYLOAD_PAIRS 8704u
#define PRIMARY_PAYLOAD_PAIRS (4096u + 512u)
#define SECONDARY_PAYLOAD_PAIRS 4096u

static void drain_startup_payload(unsigned int count)
{
	unsigned int i;
	for (i = 0u; i < count; ++i)
		assert(cp100fx_startup_accept_pair(0u, 0u) == CP100FX_STARTUP_DATA);
}

int main(void)
{
	unsigned int i;

	cp100fx_audio_init();
	cp100fx_set_master_volume(74u);
	cp100fx_set_expression_volume(127u);

	cp100fx_startup_begin();
	assert(cp100fx_startup_accept_pair(0u, 0u) == CP100FX_STARTUP_DATA);
	drain_startup_payload(STARTUP_PAYLOAD_PAIRS);
	assert(cp100fx_startup_accept_pair(2u, 2u) == CP100FX_STARTUP_DATA);
	drain_startup_payload(STARTUP_PAYLOAD_PAIRS);
	assert(cp100fx_startup_accept_pair(100u, 100u) ==
			CP100FX_STARTUP_COMPLETE);
	assert(cp100fx_startup_accept_pair(100u, 100u) ==
			CP100FX_STARTUP_COMPLETE);

	cp100fx_runtime_begin();
	assert(cp100fx_runtime_accept_pair(0u, 21u) ==
			CP100FX_RUNTIME_PARAMETER);
	assert(cp100fx_get_expression_volume() == 0u);
	assert(cp100fx_get_master_volume() == 74u);
	assert(cp100fx_runtime_end() == CP100FX_RUNTIME_END_OK);

	cp100fx_runtime_begin();
	assert(cp100fx_runtime_accept_pair(127u, 21u) ==
			CP100FX_RUNTIME_PARAMETER);
	assert(cp100fx_get_expression_volume() == 127u);
	assert(cp100fx_get_master_volume() == 74u);
	assert(cp100fx_get_effective_volume() == 74u);
	assert(cp100fx_runtime_end() == CP100FX_RUNTIME_END_OK);

	cp100fx_runtime_begin();
	assert(cp100fx_runtime_accept_pair(25u, 2u) ==
			CP100FX_RUNTIME_BULK_CANDIDATE);
	assert(cp100fx_runtime_accept_pair(0u, 0u) == CP100FX_RUNTIME_BULK_DATA);
	for (i = 1u; i < PRIMARY_PAYLOAD_PAIRS - 1u; ++i)
		assert(cp100fx_runtime_accept_pair(0u, 0u) ==
				CP100FX_RUNTIME_BULK_DATA);
	assert(cp100fx_runtime_accept_pair(0u, 0u) ==
			CP100FX_RUNTIME_BULK_COMPLETE);
	assert(cp100fx_runtime_end() == CP100FX_RUNTIME_END_OK);

	cp100fx_runtime_begin();
	assert(cp100fx_runtime_accept_pair(0u, 18u) ==
			CP100FX_RUNTIME_BULK_CANDIDATE);
	assert(cp100fx_runtime_accept_pair(0u, 0u) == CP100FX_RUNTIME_BULK_DATA);
	for (i = 1u; i < SECONDARY_PAYLOAD_PAIRS - 1u; ++i)
		assert(cp100fx_runtime_accept_pair(0u, 0u) ==
				CP100FX_RUNTIME_BULK_DATA);
	assert(cp100fx_runtime_accept_pair(0u, 0u) ==
			CP100FX_RUNTIME_BULK_COMPLETE);
	assert(cp100fx_runtime_end() == CP100FX_RUNTIME_END_OK);

	cp100fx_runtime_begin();
	assert(cp100fx_runtime_accept_pair(1u, 2u) ==
			CP100FX_RUNTIME_BULK_CANDIDATE);
	assert(cp100fx_runtime_accept_pair(0u, 0u) == CP100FX_RUNTIME_BULK_DATA);
	assert(cp100fx_runtime_end() == CP100FX_RUNTIME_END_TRUNCATED);
	assert(cp100fx_get_master_volume() == 74u);

	return 0;
}

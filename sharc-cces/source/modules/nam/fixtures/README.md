# Local NAM fixtures

Generated headers (not tracked): `nam_audio_fixture.h` for CP100FX_NAM_AUDIO_TEST=1 and `nam_trained_fixture.h` for CP100FX_NAM_PROFILE=1 plus CP100FX_NAM_TRAINED=1. Normal builds and ordinary host tests require neither. Generate with `python tools/prepare_audio.py model.nam` or `python tools/prepare_trained.py model.nam` from the repository root (build the host oracle first for trained). Move existing local headers from ../pipeline here if desired. Never commit model weights.

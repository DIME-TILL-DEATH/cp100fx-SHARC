# Handoff — feature/pitch-adt

- Цель: Classic Pitch, Poly Pitch, Poly Octaver, ADT. Whammy — режим Pitch; Fast/Medium/Slow согласованы, Fast ориентирован на ~5 ms, остальные качество/задержка. Poly Octaver только ±1, Dry, ≤5% пикового block budget. ADT ровно одна дополнительная гитара после NAM/IR, mono L → stereo.
- Все четыре C-прототипа в [effect-library/pitch](effect-library/pitch/README.md); Classic/ADT улучшены, Poly — простой STFT reference, Terrarium C port. Изолированные тесты и санитайзеры. [VST3](effect-library/pitch/vst3/README.md) для прослушивания, Windows x64 / macOS Universal 2 сборка через pitch-vst3.yml, проверить CI/артефакты и загрузку в DAW / SuperRack Performer.
- Ближайшее: сравнительное прослушивание DI (Fast/Medium/Slow, 100% wet, аккорды, низкие ноты, EXP), quality regression; сравнить Poly с BACF/SOLA, фазовая привязка/транзиенты. Октавер: целевые замеры 80/64/48/32 полос и оптимизация sqrt/SIMD с проверкой качества.
- CCES/MAP/SHARC benchmark не проведены. Нужны пик, PM/DM, задержка и полный тракт с A2-Full. Не интегрировать в Audio ISR, DSP3, STM32, Apps до принятия алгоритмов.

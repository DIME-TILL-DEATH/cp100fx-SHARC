# Handoff — feature/pitch-adt

- Цель: четыре независимых эффекта — Classic Pitch Shift, Poly Pitch Shift, Poly Octaver, ADT. Whammy — режим управления pitch, не пятый эффект. ADT mono L → stereo после NAM/IR; никакого второго NAM.
- Исследование, ограничения и команды: [effect-library/pitch/README.md](effect-library/pitch/README.md). Начальные C-прототипы Classic/ADT/Poly Octaver и host-тесты в этой папке; не интегрированы.
- Ближайшее: проверить host CI; сравнить 4/5 ms окна Classic на DI (100% wet), улучшить anti-alias и склейку; проверить C-порт Terrarium ±1 октава, замерить и оптимизировать банк, затем BACF/альтернативы для Poly.
- Критерии: pitch ≤5 ms дополнительной задержки (также отдельно измерить полный тракт), Poly Octaver ≤5% реального block budget при обоих голосах; измерять пик, PM/DM и совместимость с A2-Full. Если качество не достигается, не маскировать компромисс.
- CCES/MAP/target ещё не проверены. Изменения DSP3/STM32/apps/Audio ISR не разрешены на этом этапе.

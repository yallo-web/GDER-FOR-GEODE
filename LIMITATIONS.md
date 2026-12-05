# Честное описание технических ограничений (Architecture & Geode API Boundaries)

1. **Ограничения восстановления состояния Platformer Mode**:
   - Мод сохраняет и восстанавливает доступное через Geometry Dash `PlayLayer` / `PlayerObject` / `GJEffectManager` состояние: координаты P1/P2, скорости (`m_xVelocity`, `m_yVelocity`, `m_platformerXVelocity`), форму, гравитацию, размер, режим Dual, камеру (позиция, zoom, offset), время прохождения, попытки и счётчики `m_itemCountMap`.
   - **Честное ограничение**: Внутренние незавершённые таймеры триггеров `Spawn`, mid-flight твины `Move/Rotate` и произвольные GPU uniform-параметры post-process шейдеров не сериализуются движком Geometry Dash напрямую через публичный Geode API и пересчитываются от последней контрольной точки/состояния счётчиков. Эти флаги явно фиксируются в `PlatformerSaveSlot` (`dynamicSpawnTriggersPartiallyRestored`, `arbitraryShaderUniformsRestored`) и показываются пользователю в отчёте совместимости.
2. **Официальные облачные сохранения GD**:
   - `local.save` и резервные копии `CCGameManager.dat` / `CCLocalLevels.dat` являются локальными снимками и **не заменяют** официальный облачный аккаунт RobTop.
3. **Серверные данные Better Info**:
   - Если комментарии или онлайн-метаданные уровня недоступны локально/без сети, `InfoCollector` честно отмечает `serverCommentsAvailable = false` и не выдумывает серверную статистику.
4. **Сборка `.geode` бинарника**:
   - Ядро C++23 (сериализация `local.save`, CRC32, Platformer/Classic логика, Undo/Redo, QR-генератор, TCP/UDP LAN-транспорт) компилируется и проходит тесты на Linux `g++ -std=c++23`. Итоговая линковка `libGDER-MOD.so` и упаковка `GDER-MOD.geode` требуют Android NDK + Geode SDK v5.0.0 (`geode build -p android64` в `.github/workflows/build.yml`).

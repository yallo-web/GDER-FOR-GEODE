# Установка GDER MOD ULTIMATE на Android

1. Установите **Geometry Dash 2.2081** и официальный **Geode Launcher** для Android (ARM64).
2. Получите файл **`GDER-MOD.geode`**:
   - В GitHub репозитории перейдите во вкладку **Actions** -> **Build GDER-MOD Android Geode** -> выберите последний успешный запуск и скачайте артефакт `GDER-MOD-android64` (или `GDER-MOD-android32` для 32-битных устройств).
   - Либо соберите локально при установленных Geode CLI + Android NDK:
     ```bash
     cd GDER-MOD
     geode build -p android64
     ```
3. Скопируйте `.geode` файл на устройство Android (например, в `Download/`).
4. Откройте **Geode Launcher** -> раздел **Mods** -> нажмите **Install from file** (или иконку `+`) -> выберите `GDER-MOD.geode`.
5. Перезапустите Geometry Dash через Geode Launcher. В главном меню появится кнопка **GDER MOD**.
6. Все сохранения хранятся в защищённом файле `local.save` с резервными копиями в подкаталоге `backups/` внутри папки сохранений мода (`Mod::get()->getSaveDir()`).

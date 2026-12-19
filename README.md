# vdcrypt

Консольная утилита для Linux, упрощающая работу с зашифрованными файлами-образами на базе LUKS2 и `dm-crypt` поверх библиотеки `libcryptsetup`.

`vdcrypt` берёт на себя весь цикл работы с виртуальными дисками: от выделения образа и подключения `loop`-устройства до форматирования в `ext4`, управления ключами и генерации конфигурации для `systemd`.

## Основные возможности

- Создание зашифрованных файлов-образов LUKS2 с файловой системой `ext4`
- Подключение `loop`-устройств, разблокировка, монтирование и корректное закрытие томов
- Поддержка фраз-паролей через `stdin` и ключевых файлов
- Добавление, смена и удаление ключевых слотов с защитой последнего активного слота
- Резервное копирование и восстановление заголовка LUKS2 с проверкой целостности копии
- Диагностика контейнеров: проверка формата, просмотр метаданных и проверка пароля без открытия тома
- Генерация записи для `/etc/crypttab` и файла службы `systemd`
- Запись событий в системный журнал `journald` / `syslog`

## Особенности работы и безопасность

- Утилита работает только в Linux и предназначена исключительно для файлов-образов и `loop`-устройств. Физические блочные диски вроде `/dev/sda` или `/dev/nvme0n1` заблокированы.
- Пароли нельзя передавать через аргументы командной строки или переменные окружения — ввод идёт только через `stdin` с отключением эха в терминале.
- Для ключевых файлов требуются права доступа не шире `0600`.
- Операции с `loop`-устройствами, `device-mapper` и монтированием требуют прав `root`.

## Требования

Для сборки и работы на Fedora Linux понадобятся:

```bash
sudo dnf install -y \
    clang cmake ninja-build pkgconf-pkg-config \
    cryptsetup cryptsetup-devel e2fsprogs util-linux rpm-build
```

Зависимости `CLI11` и `Catch2` скачиваются автоматически при конфигурации CMake.

## Сборка и установка

### Сборка из исходников

```bash
git clone https://github.com/MakoQn/vdcrypt.git
cd vdcrypt

cmake --preset clang-debug
cmake --build --preset clang-debug
```

Собранный бинарник появится в `bin/Linux-x86_64-Debug/vdcrypt`.

Для запуска модульных тестов (прав `root` не требуют):

```bash
ctest --preset clang-debug --output-on-failure
```

### Сборка и установка RPM-пакета

```bash
cmake --preset clang-release
cmake --build --preset clang-release

cpack -G RPM \
    --config build/Linux-x86_64-Release/CPackConfig.cmake \
    -B build/Linux-x86_64-Release/packages

sudo dnf install -y ./build/Linux-x86_64-Release/packages/vdcrypt-0.1.0-1.x86_64.rpm
```

## Примеры использования

### Создание, открытие и закрытие контейнера

```bash
# Создать образ на 256 МБ с настройками по умолчанию (AES-XTS, 512 бит, сектор 4096, Argon2id)
sudo vdcrypt create /var/lib/vdcrypt/vault.img --mapper vault --size 256

# Или указать параметры шифрования вручную
sudo vdcrypt create /var/lib/vdcrypt/vault.img \
    --mapper vault --size 256 \
    --cipher aes --cipher-mode xts-plain64 \
    --key-bits 512 --sector-size 4096 --kdf argon2id

# Открыть и смонтировать по фразе-паролю
sudo vdcrypt open /var/lib/vdcrypt/vault.img --mapper vault --mount /mnt/vault

# Открыть по ключевому файлу
sudo vdcrypt open /var/lib/vdcrypt/vault.img --mapper vault --keyfile /etc/keys/vault.key --mount /mnt/vault

# Размонтировать и закрыть
sudo vdcrypt close /var/lib/vdcrypt/vault.img --mapper vault --mount /mnt/vault
```

### Управление ключами и заголовком

```bash
# Добавить новый ключевой слот (с фразой-паролем или ключевым файлом)
sudo vdcrypt key-add /var/lib/vdcrypt/vault.img
sudo vdcrypt key-add /var/lib/vdcrypt/vault.img --keyfile /etc/keys/vault.key

# Сменить фразу-пароль или удалить слот
sudo vdcrypt key-change /var/lib/vdcrypt/vault.img
sudo vdcrypt key-remove /var/lib/vdcrypt/vault.img --slot 1

# Резервная копия и восстановление заголовка LUKS2
sudo vdcrypt backup /var/lib/vdcrypt/vault.img --output /var/backups/vault.header
sudo vdcrypt restore /var/lib/vdcrypt/vault.img --input /var/backups/vault.header
```

Повреждение заголовка LUKS2 без резервной копии ведёт к потере доступа ко всем данным внутри образа. Восстановление заголовка перезаписывает текущие ключевые слоты состоянием из копии.

### Диагностика и автоподключение через systemd

```bash
# Проверить, является ли файл контейнером LUKS2 (возвращает 0 или 1)
sudo vdcrypt is-luks /var/lib/vdcrypt/vault.img

# Показать метаданные и активные слоты
sudo vdcrypt info /var/lib/vdcrypt/vault.img

# Проверить фразу-пароль без открытия тома (возвращает 0 или 1)
sudo vdcrypt verify /var/lib/vdcrypt/vault.img

# Сгенерировать строку для /etc/crypttab и юнит systemd
sudo vdcrypt crypttab /var/lib/vdcrypt/vault.img \
    --mapper vault \
    --unit-output /etc/systemd/system/vdcrypt-loop@vault.service
```

Логи событий можно посмотреть через `journalctl`:

```bash
sudo journalctl -t vdcrypt -n 50
```

## Лицензия

MIT
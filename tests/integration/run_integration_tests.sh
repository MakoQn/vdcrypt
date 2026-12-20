#!/usr/bin/env bash
set -euo pipefail

set +x
set +a
umask 077

export LC_ALL=C.UTF-8
export PATH=/usr/sbin:/usr/bin:/sbin:/bin

fail()
{
    printf '[FAIL] %s\n' "$1" >&2
    exit 1
}

step()
{
    printf '\n[TEST] %s\n' "$1"
}

success()
{
    printf '[OK] %s\n' "$1"
}

check_requirements()
{
    local program

    (( EUID == 0 )) || fail "Необходим запуск от имени root"

    for program in \
        vdcrypt cryptsetup losetup mkfs.ext4 dd sha256sum \
        systemd-analyze journalctl mount umount mountpoint \
        findmnt udevadm unshare bash env grep awk od tr \
        mktemp mkdir rm chmod stat date sleep dirname cat
    do
        command -v "$program" >/dev/null 2>&1 ||
            fail "Не найдена программа $program"
    done

    [[ -d /sys/block ]] || fail "Недоступна подсистема блочных устройств"
    [[ -c /dev/loop-control ]] || fail "Недоступно устройство /dev/loop-control"

    env --default-signal=INT true ||
        fail "Не поддерживается восстановление обработки SIGINT"
}

mapper_block()
{
    local directory
    local name

    for directory in /sys/block/dm-*; do
        [[ -r "$directory/dm/name" ]] || continue
        IFS= read -r name < "$directory/dm/name" || continue
        [[ "$name" == "$mapper_name" ]] || continue

        printf '%s\n' "$directory"
        return 0
    done

    return 0
}

owned_loop()
{
    local device=$1
    local backing_file

    [[ "$device" =~ ^loop[0-9]+$ ]] || return 1
    [[ -r "/sys/block/$device/loop/backing_file" ]] || return 1

    IFS= read -r backing_file < "/sys/block/$device/loop/backing_file" ||
        return 1

    backing_file=${backing_file%" (deleted)"}

    case "$backing_file" in
        "$container_image"|"$native_image"|"$limited_image"|"$interrupted_image"|"$plain_image")
            return 0
            ;;
        *)
            return 1
            ;;
    esac
}

owned_loops()
{
    local directory
    local device

    for directory in /sys/block/loop[0-9]*; do
        device=${directory##*/}

        owned_loop "$device" || continue

        printf '/dev/%s\n' "$device"
    done

    return 0
}

owned_mapper()
{
    local directory=$1
    local -a devices

    devices=("$directory"/slaves/*)

    (( ${#devices[@]} == 1 )) || return 1

    owned_loop "${devices[0]##*/}"
}

unmount_if_needed()
{
    local directory=$1
    local status=0

    [[ -d "$directory" ]] || return 0

    mountpoint -q "$directory" || status=$?

    case "$status" in
        0)
            umount -- "$directory"
            ;;
        32)
            return 0
            ;;
        *)
            return 1
            ;;
    esac
}

resources_released()
{
    [[ ! -e "$mapper_path" && ! -L "$mapper_path" ]] || return 1
    [[ -z "$(mapper_block)" ]] || return 1
    [[ -z "$(owned_loops)" ]] || return 1

    return 0
}

wait_for_release()
{
    udevadm settle --timeout=10 || return 1

    for _ in {1..30}; do
        if resources_released; then
            return 0
        fi

        sleep 0.1
    done

    return 1
}

release_mapper()
{
    local directory

    directory=$(mapper_block) || return 1

    [[ -n "$directory" ]] || return 0

    owned_mapper "$directory" || return 1

    cryptsetup close "$mapper_name" || return 1
    udevadm settle --timeout=10 || return 1
}

release_loops()
{
    local device

    for device in $(owned_loops); do
        owned_loop "${device##*/}" || continue

        losetup -d "$device" || return 1
    done

    return 0
}

release_resources()
{
    unmount_if_needed "$mount_directory" || return 1

    udevadm settle --timeout=10 || return 1

    release_mapper || return 1
    release_loops || return 1

    wait_for_release || return 1

    unmount_if_needed "$limited_directory" || return 1
}

cleanup()
{
    local status=$?

    trap - EXIT
    trap '' INT TERM HUP

    set +e

    if [[ -n "$background_process" ]]; then
        kill -TERM "$background_process" 2>/dev/null
        wait "$background_process" 2>/dev/null
    fi

    if ! release_resources; then
        printf '[FAIL] Не удалось безопасно освободить ресурсы\n' >&2
        printf '[FAIL] Сохранён временный каталог %s\n' "$working_directory" >&2
        exit 1
    fi

    if ! rm -rf --one-file-system -- "$working_directory"; then
        printf '[FAIL] Не удалось удалить временный каталог\n' >&2
        exit 1
    fi

    if (( status == 0 )); then
        printf '\n[OK] Все интеграционные проверки успешно завершены\n'
    fi

    exit "$status"
}

assert_closed()
{
    if mountpoint -q "$mount_directory"; then
        fail "Файловая система осталась смонтированной"
    fi

    wait_for_release ||
        fail "После операции остался маппер или связанное loop-устройство"
}

assert_mounted()
{
    local source

    mountpoint -q "$mount_directory" ||
        fail "Контейнер не смонтирован"

    [[ -b "$mapper_path" ]] ||
        fail "Не найдено целевое устройство device-mapper"

    source=$(findmnt -rn -M "$mount_directory" -o SOURCE)

    [[ "$source" -ef "$mapper_path" ]] ||
        fail "Смонтировано другое блочное устройство"

    local directory

    directory=$(mapper_block)

    [[ -n "$directory" ]] ||
        fail "Маппер отсутствует в sysfs"

    owned_mapper "$directory" ||
        fail "Маппер не связан с временным образом"
}

expect_status()
{
    local expected=$1
    local actual=0

    shift

    "$@" > "$command_output" 2> "$command_errors" || actual=$?

    if (( actual != expected )); then
        printf '[FAIL] Команда %s вернула код %s, ожидался %s\n' \
            "$1" "$actual" "$expected" >&2

        exit 1
    fi
}

expect_rejection()
{
    local message=$1

    shift

    expect_status 1 "$@"

    grep -Fq -- "$message" "$command_errors" ||
        fail "Отказ произошёл по неожиданной причине"
}

expect_output()
{
    grep -Eq -- "$1" "$command_output" ||
        fail "В выводе отсутствует ожидаемое значение $1"
}

generate_passphrases()
{
    initial_passphrase=$(cat /proc/sys/kernel/random/uuid)
    second_passphrase=$(cat /proc/sys/kernel/random/uuid)
    replacement_passphrase=$(cat /proc/sys/kernel/random/uuid)
    incorrect_passphrase=$(cat /proc/sys/kernel/random/uuid)
    native_passphrase=$(cat /proc/sys/kernel/random/uuid)
    interrupt_passphrase=$(cat /proc/sys/kernel/random/uuid)
    key_file_contents=$(cat /proc/sys/kernel/random/uuid)

    printf '%s' "$key_file_contents" > "$key_file"
    chmod 0600 "$key_file"
}

check_information()
{
    expect_status 0 vdcrypt info "$container_image"

    expect_output '^UUID:[[:space:]]+[[:xdigit:]]{8}-[[:xdigit:]]{4}-[[:xdigit:]]{4}-[[:xdigit:]]{4}-[[:xdigit:]]{12}$'
    expect_output '^Cipher:[[:space:]]+aes$'
    expect_output '^Cipher mode:[[:space:]]+xts-plain64$'
    expect_output '^Key size:[[:space:]]+512 bits$'
    expect_output '^Sector size:[[:space:]]+4096 bytes$'
    expect_output '^KDF:[[:space:]]+argon2id$'
    expect_output '^Active key slots:[[:space:]]+0$'

    volume_uuid=$(awk '/^UUID:/ {print $2}' "$command_output")

    [[ "$volume_uuid" == "$(cryptsetup luksUUID "$container_image")" ]] ||
        fail "UUID отличается от результата cryptsetup"
}

check_creation()
{
    step "Создание контейнера LUKS2 размером 64 МБ"

    vdcrypt create \
        --image "$container_image" \
        --mapper "$mapper_name" \
        --size 64 \
        <<< "$initial_passphrase"

    [[ -f "$container_image" ]] ||
        fail "Файл-образ не создан"

    [[ "$(stat -c '%s' "$container_image")" == 67108864 ]] ||
        fail "Неверный размер файла-образа"

    assert_closed

    expect_status 0 vdcrypt is-luks "$container_image"
    expect_output 'Обнаружен заголовок LUKS2'

    check_information

    success "Создание контейнера и проверка метаданных"
}

check_passphrase()
{
    local expected=$1

    expect_status "$expected" vdcrypt verify "$container_image"

    if (( expected == 0 )); then
        expect_output 'Фраза-пароль принята'
        return 0
    fi

    expect_output 'Фраза-пароль отклонена'
}

check_initial_verification()
{
    step "Проверка правильной и неправильной фраз-паролей"

    check_passphrase 0 <<< "$initial_passphrase"
    check_passphrase 1 <<< "$incorrect_passphrase"

    assert_closed

    success "Коды завершения verify соответствуют ожидаемым"
}

open_container()
{
    vdcrypt open \
        "$1" \
        --mapper "$mapper_name" \
        --mount "$mount_directory"

    assert_mounted
}

close_container()
{
    vdcrypt close \
        "$1" \
        --mapper "$mapper_name" \
        --mount "$mount_directory"

    assert_closed
}

write_test_file()
{
    local checksum_file=$1

    dd if=/dev/urandom \
        of="$mount_directory/payload.bin" \
        bs=1M count=4 conv=fsync status=none

    sha256sum "$mount_directory/payload.bin" > "$checksum_file"

    [[ -s "$checksum_file" ]] ||
        fail "Контрольная сумма не сохранена"
}

check_test_file()
{
    sha256sum --check --status "$1" ||
        fail "Контрольная сумма тестового файла изменилась"
}

check_full_cycle()
{
    step "Открытие, запись, закрытие и повторное открытие"

    open_container "$container_image" <<< "$initial_passphrase"

    write_test_file "$original_checksum"

    close_container "$container_image"

    open_container "$container_image" <<< "$initial_passphrase"

    check_test_file "$original_checksum"

    close_container "$container_image"

    success "Данные сохранились после повторного открытия"
}

attach_image()
{
    local image=$1

    assert_closed

    attached_loop=$(losetup --find --show --nooverlap -- "$image")

    [[ -b "$attached_loop" ]] ||
        fail "Не удалось подключить loop-устройство"

    owned_loop "${attached_loop##*/}" ||
        fail "Подключённое loop-устройство не принадлежит тесту"
}

detach_image()
{
    owned_loop "${attached_loop##*/}" ||
        fail "Отказ отключения постороннего loop-устройства"

    losetup -d "$attached_loop"

    assert_closed

    attached_loop=
}

close_native_mapper()
{
    local directory

    directory=$(mapper_block)

    [[ -n "$directory" ]] ||
        fail "Не найден созданный cryptsetup маппер"

    owned_mapper "$directory" ||
        fail "Отказ закрытия постороннего маппера"

    cryptsetup close "$mapper_name"

    udevadm settle --timeout=10
}

check_vdcrypt_to_cryptsetup()
{
    step "Открытие контейнера vdcrypt штатным cryptsetup"

    attach_image "$container_image"

    printf '%s' "$initial_passphrase" |
        cryptsetup open \
            --type luks2 \
            --key-file=- \
            "$attached_loop" \
            "$mapper_name"

    mount -t ext4 "$mapper_path" "$mount_directory"

    assert_mounted

    check_test_file "$original_checksum"

    umount "$mount_directory"

    close_native_mapper
    detach_image

    success "Совместимость vdcrypt с cryptsetup подтверждена"
}

create_native_container()
{
    dd if=/dev/zero \
        of="$native_image" \
        bs=1M count=64 status=none

    attach_image "$native_image"

    printf '%s' "$native_passphrase" |
        cryptsetup luksFormat \
            --type luks2 \
            --batch-mode \
            --cipher aes-xts-plain64 \
            --key-size 512 \
            --sector-size 4096 \
            --pbkdf argon2id \
            --key-file=- \
            "$attached_loop"

    printf '%s' "$native_passphrase" |
        cryptsetup open \
            --type luks2 \
            --key-file=- \
            "$attached_loop" \
            "$mapper_name"

    [[ -b "$mapper_path" ]] ||
        fail "Штатный cryptsetup не создал маппер"

    owned_mapper "$(mapper_block)" ||
        fail "Маппер штатного контейнера не принадлежит тесту"

    mkfs.ext4 -F -q "$mapper_path"

    close_native_mapper
    detach_image
}

check_cryptsetup_to_vdcrypt()
{
    step "Открытие штатного контейнера cryptsetup через vdcrypt"

    create_native_container

    open_container "$native_image" <<< "$native_passphrase"

    write_test_file "$native_checksum"
    check_test_file "$native_checksum"

    close_container "$native_image"

    open_container "$native_image" <<< "$native_passphrase"

    check_test_file "$native_checksum"

    close_container "$native_image"

    rm -- "$native_image"

    success "Совместимость cryptsetup с vdcrypt подтверждена"
}

active_slots()
{
    vdcrypt info "$container_image" |
        awk -F ':' '/^Active key slots:/ {
            sub(/^[[:space:]]+/, "", $2)
            print $2
        }'
}

assert_active_slot()
{
    local slots

    slots=$(active_slots)

    [[ " $slots " == *" $1 "* ]] ||
        fail "Ключевой слот $1 отсутствует в списке активных"
}

assert_removed_slot()
{
    local slots

    slots=$(active_slots)

    [[ " $slots " != *" $1 "* ]] ||
        fail "Ключевой слот $1 остался активным"
}

check_key_addition()
{
    step "Добавление фразы-пароля и ключевого файла"

    second_slot=$(
        vdcrypt key-add "$container_image" \
            <<< "$initial_passphrase"$'\n'"$second_passphrase"
    )

    [[ "$second_slot" =~ ^[0-9]+$ ]] ||
        fail "Получен некорректный номер второго ключевого слота"

    [[ "$second_slot" != 0 ]] ||
        fail "Второй ключевой слот совпадает с первоначальным"

    assert_active_slot "$second_slot"

    check_passphrase 0 <<< "$second_passphrase"

    key_file_slot=$(
        vdcrypt key-add "$container_image" \
            --keyfile "$key_file" \
            <<< "$initial_passphrase"
    )

    [[ "$key_file_slot" =~ ^[0-9]+$ ]] ||
        fail "Получен некорректный номер ключевого слота файла"

    [[ "$key_file_slot" != 0 && "$key_file_slot" != "$second_slot" ]] ||
        fail "Номера добавленных ключевых слотов совпадают"

    assert_active_slot "$key_file_slot"

    success "Оба ключевых слота добавлены"
}

check_key_file()
{
    step "Проверка открытия ключевым файлом с правами 0600 и 0644"

    chmod 0600 "$key_file"

    vdcrypt open \
        "$container_image" \
        --mapper "$mapper_name" \
        --mount "$mount_directory" \
        --keyfile "$key_file" \
        </dev/null

    assert_mounted

    check_test_file "$original_checksum"

    close_container "$container_image"

    chmod 0644 "$key_file"

    expect_rejection "Права на ключевой файл шире 0600" \
        vdcrypt open "$container_image" \
        --mapper "$mapper_name" \
        --keyfile "$key_file" \
        </dev/null

    chmod 0600 "$key_file"

    assert_closed

    success "Проверка прав ключевого файла работает"
}

check_key_change()
{
    step "Изменение первоначальной фразы-пароля"

    vdcrypt key-change "$container_image" \
        <<< "$initial_passphrase"$'\n'"$replacement_passphrase"

    check_passphrase 1 <<< "$initial_passphrase"
    check_passphrase 0 <<< "$replacement_passphrase"
    check_passphrase 0 <<< "$second_passphrase"

    assert_closed

    success "Старая фраза-пароль отклонена, новая принята"
}

check_key_removal()
{
    local remaining_slot

    step "Удаление добавленных ключевых слотов"

    vdcrypt key-remove "$container_image" --slot "$second_slot"

    assert_removed_slot "$second_slot"

    check_passphrase 1 <<< "$second_passphrase"

    vdcrypt key-remove "$container_image" --slot "$key_file_slot"

    assert_removed_slot "$key_file_slot"

    remaining_slot=$(active_slots)

    [[ "$remaining_slot" =~ ^[0-9]+$ ]] ||
        fail "После удаления должен остаться один активный ключевой слот"

    expect_rejection "Нельзя удалить последний активный ключевой слот" \
        vdcrypt key-remove "$container_image" --slot "$remaining_slot"

    [[ "$(active_slots)" == "$remaining_slot" ]] ||
        fail "Последний активный ключевой слот изменился"

    check_passphrase 0 <<< "$replacement_passphrase"

    assert_closed

    success "Защита последнего активного ключевого слота подтверждена"
}

check_crypttab()
{
    local template_path
    local entry

    step "Формирование crypttab и проверка служб systemd"

    entry=$(
        vdcrypt crypttab \
            "$container_image" \
            --mapper "$mapper_name" \
            --unit-output "$generated_unit"
    )

    [[ "$entry" == "$mapper_name UUID=$volume_uuid none luks,nofail" ]] ||
        fail "Сформирована неверная запись crypttab"

    [[ -s "$generated_unit" ]] ||
        fail "Файл службы systemd не создан"

    grep -Fq -- "$container_image" "$generated_unit" ||
        fail "В службе отсутствует путь к файлу-образу"

    systemd-analyze verify "$generated_unit"

    template_path=/usr/share/doc/vdcrypt/vdcrypt-loop@.service

    if [[ ! -f "$template_path" ]]; then
        template_path="$script_directory/../../packaging/vdcrypt-loop@.service"
    fi

    [[ -f "$template_path" ]] ||
        fail "Не найден шаблон службы vdcrypt-loop@.service"

    systemd-analyze verify "$template_path"

    success "Конфигурация crypttab и обе службы проверены"
}

damage_test_header()
{
    local header_size
    local secondary_signature

    assert_closed

    [[ -f "$container_image" && ! -L "$container_image" ]] ||
        fail "Ожидался обычный временный файл-образ"

    [[ -s "$header_backup" ]] ||
        fail "Отсутствует резервная копия заголовка LUKS2"

    header_size=$(
        od --endian=big -An -tu8 -j8 -N8 "$container_image" |
            tr -d '[:space:]'
    )

    [[ "$header_size" =~ ^[0-9]+$ ]] ||
        fail "Не удалось определить размер области метаданных"

    (( header_size >= 16384 && header_size <= 4194304 )) ||
        fail "Недопустимый размер области метаданных"

    (( header_size % 4096 == 0 )) ||
        fail "Неверное выравнивание области метаданных"

    secondary_signature=$(
        dd if="$container_image" bs=1 skip="$header_size" count=4 status=none
    )

    [[ "$secondary_signature" == SKUL ]] ||
        fail "Вторая копия заголовка LUKS2 не обнаружена"

    dd if=/dev/zero of="$container_image" \
        bs=4096 count=4 conv=notrunc status=none

    dd if=/dev/zero of="$container_image" \
        bs=4096 seek="$((header_size / 4096))" \
        count=1 conv=notrunc,fsync status=none
}

check_header_recovery()
{
    step "Резервное копирование и восстановление заголовка LUKS2"

    vdcrypt backup "$container_image" --output "$header_backup"

    [[ -s "$header_backup" ]] ||
        fail "Резервная копия заголовка не создана"

    chmod 0600 "$header_backup"

    damage_test_header

    expect_status 1 vdcrypt is-luks "$container_image"
    expect_output 'Заголовок LUKS2 не обнаружен'

    expect_rejection "Не удалось загрузить заголовок LUKS2" \
        vdcrypt open "$container_image" \
        --mapper "$mapper_name" \
        <<< "$replacement_passphrase"

    assert_closed

    vdcrypt restore "$container_image" --input "$header_backup"

    expect_status 0 vdcrypt is-luks "$container_image"

    [[ "$(cryptsetup luksUUID "$container_image")" == "$volume_uuid" ]] ||
        fail "UUID изменился после восстановления заголовка"

    open_container "$container_image" <<< "$replacement_passphrase"

    check_test_file "$original_checksum"

    close_container "$container_image"

    success "Заголовок восстановлен, исходная контрольная сумма совпадает"
}

isolated_device_command()
{
    unshare --mount --propagation private -- \
        bash -euc '
            mount --bind "$1" /dev
            shift
            exec vdcrypt "$@"
        ' vdcrypt-device-test "$isolated_devices" "$@"
}

check_physical_device_rejection()
{
    step "Отказ обработки запрещённого пути /dev/sda"

    mkdir -m 0700 "$isolated_devices"
    : > "$isolated_devices/sda"

    expect_rejection "Указан запрещённый путь к блочному устройству" \
        isolated_device_command is-luks /dev/sda \
        </dev/null

    expect_rejection "Указан запрещённый путь к блочному устройству" \
        isolated_device_command create /dev/sda \
        --mapper "$mapper_name" \
        --size 64 \
        <<< "$initial_passphrase"

    [[ ! -s "$isolated_devices/sda" ]] ||
        fail "Содержимое имитатора физического устройства изменилось"

    assert_closed

    success "Запрещённый путь отклонён доменным слоем"
}

check_plain_file()
{
    step "Проверка обычного файла без заголовка LUKS2"

    dd if=/dev/zero of="$plain_image" \
        bs=1M count=4 status=none

    expect_status 1 vdcrypt is-luks "$plain_image"

    expect_output 'Заголовок LUKS2 не обнаружен'

    assert_closed

    rm -- "$plain_image"

    success "Обычный файл корректно распознан"
}

check_insufficient_space()
{
    step "Нехватка места на временной файловой системе размером 24 МБ"

    mount -t tmpfs \
        -o size=24M,mode=0700,nosuid,nodev \
        tmpfs "$limited_directory"

    mountpoint -q "$limited_directory" ||
        fail "Не удалось смонтировать ограниченную файловую систему"

    expect_rejection "posix_fallocate" \
        vdcrypt create "$limited_image" \
        --mapper "$mapper_name" \
        --size 64 \
        <<< "$initial_passphrase"

    grep -Fq 'No space left on device' "$command_errors" ||
        fail "Ошибка создания не соответствует нехватке места"

    [[ ! -e "$limited_image" && ! -L "$limited_image" ]] ||
        fail "После нехватки места остался недосозданный файл"

    assert_closed

    umount "$limited_directory"

    success "После нехватки места ресурсы освобождены"
}

check_interruption()
{
    local status=0
    local signal_sent=0

    step "Прерывание создания контейнера сигналом SIGINT"

    assert_closed

    env --default-signal=INT \
        vdcrypt create "$interrupted_image" \
        --mapper "$mapper_name" \
        --size 128 \
        --kdf argon2id \
        > "$working_directory/interrupt.out" \
        2> "$working_directory/interrupt.err" \
        <<< "$interrupt_passphrase" &

    background_process=$!

    sleep 0.2

    if kill -INT "$background_process" 2>/dev/null; then
        signal_sent=1
    fi

    wait "$background_process" || status=$?

    background_process=

    (( signal_sent == 1 )) ||
        fail "Процесс завершился до отправки SIGINT"

    printf '[INFO] Код завершения после SIGINT = %s\n' "$status"

    if (( status != 130 )); then
        printf '[FAIL] Не подтверждено завершение процесса сигналом SIGINT\n' >&2
        interruption_failed=1
    fi

    if ! wait_for_release; then
        printf '[FAIL] После SIGINT остались активные ресурсы\n' >&2
        printf '[INFO] Маппер в sysfs = %s\n' "$(mapper_block)" >&2
        printf '[INFO] Loop-устройства = %s\n' "$(owned_loops)" >&2
        interruption_failed=1
    fi

    if [[ -e "$interrupted_image" || -L "$interrupted_image" ]]; then
        printf '[FAIL] После SIGINT остался недосозданный файл-образ\n' >&2
        interruption_failed=1
    fi

    if (( interruption_failed == 0 )); then
        success "После SIGINT устройства освобождены, недосозданный образ удалён"
    fi
}

check_audit_log()
{
    local journal_contents
    local secret

    step "Проверка событий аудита и отсутствия секретных данных"

    journalctl --sync

    journalctl \
        --quiet \
        --no-pager \
        --all \
        -t vdcrypt \
        --since "$journal_start" \
        --output=cat \
        > "$journal_file"

    [[ -s "$journal_file" ]] ||
        fail "В журнале отсутствуют события vdcrypt"

    grep -Fq 'Создан контейнер LUKS2' "$journal_file" ||
        fail "Отсутствует событие создания контейнера"

    grep -Fq 'Фраза-пароль успешно проверена' "$journal_file" ||
        fail "Отсутствует событие успешной проверки фразы-пароля"

    grep -Fq 'Проверка фразы-пароля завершилась отказом' "$journal_file" ||
        fail "Отсутствует событие отклонения фразы-пароля"

    journal_contents=$(<"$journal_file")

    for secret in \
        "$initial_passphrase" \
        "$second_passphrase" \
        "$replacement_passphrase" \
        "$incorrect_passphrase" \
        "$native_passphrase" \
        "$interrupt_passphrase" \
        "$key_file_contents"
    do
        [[ "$journal_contents" != *"$secret"* ]] ||
            fail "В журнале обнаружены секретные данные"
    done

    success "События аудита присутствуют, тестовые секреты отсутствуют"
}

initialize_environment()
{
    script_directory=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)

    working_directory=$(mktemp -d /var/tmp/vdcrypt-integration.XXXXXXXXXX)

    mapper_name="vdcryptit${working_directory##*.}"
    mapper_path="/dev/mapper/$mapper_name"

    container_image="$working_directory/container.img"
    native_image="$working_directory/native.img"
    plain_image="$working_directory/plain.img"
    interrupted_image="$working_directory/interrupted.img"

    mount_directory="$working_directory/mount"
    limited_directory="$working_directory/limited"
    limited_image="$limited_directory/limited.img"
    isolated_devices="$working_directory/devices"

    key_file="$working_directory/container.key"
    header_backup="$working_directory/container.header"
    original_checksum="$working_directory/original.sha256"
    native_checksum="$working_directory/native.sha256"
    generated_unit="$working_directory/vdcrypt-test.service"

    command_output="$working_directory/command.out"
    command_errors="$working_directory/command.err"
    journal_file="$working_directory/journal.txt"

    background_process=
    attached_loop=
    interruption_failed=0

    trap cleanup EXIT
    trap 'exit 130' INT
    trap 'exit 143' TERM
    trap 'exit 129' HUP

    mkdir -m 0700 "$mount_directory" "$limited_directory"

    resources_released ||
        fail "Обнаружен конфликт имён устройств"

    generate_passphrases

    journal_start=$(date '+%Y-%m-%d %H:%M:%S.%6N')
}

main()
{
    check_requirements
    initialize_environment

    printf '[INFO] Временный каталог %s\n' "$working_directory"
    printf '[INFO] Имя маппера %s\n' "$mapper_name"

    check_creation
    check_initial_verification
    check_full_cycle

    check_vdcrypt_to_cryptsetup
    check_cryptsetup_to_vdcrypt

    check_key_addition
    check_key_file
    check_key_change
    check_key_removal

    check_crypttab
    check_header_recovery

    check_physical_device_rejection
    check_plain_file
    check_insufficient_space
    check_interruption

    check_audit_log

    (( interruption_failed == 0 )) ||
        fail "Проверка аварийного прерывания завершилась ошибкой"

    assert_closed
}

main "$@"
#!/usr/bin/env bash
set -euo pipefail

set +x
set +a
umask 077

export LC_ALL=C
export PATH=/usr/sbin:/usr/bin:/sbin:/bin

fail()
{
    printf '[FAIL] %s\n' "$1" >&2
    exit 1
}

step()
{
    printf '\n[BENCH] %s\n' "$1"
}

check_requirements()
{
    local program

    (( EUID == 0 )) || fail "Root privileges are required"

    for program in \
        vdcrypt cryptsetup losetup mkfs.ext4 fio jq \
        mount umount mountpoint findmnt udevadm \
        dd fallocate uname lscpu grep cat \
        mktemp mkdir rm stat date realpath find sleep
    do
        command -v "$program" >/dev/null 2>&1 ||
            fail "Missing executable: $program"
    done

    [[ -c /dev/loop-control ]] ||
        fail "Loop control device is unavailable"

    [[ -r /proc/crypto ]] ||
        fail "Kernel crypto information is unavailable"

    fio --version | grep -Eq '^fio-[0-9]+' ||
        fail "The Flexible I/O Tester executable is required"
}

prepare_results()
{
    local requested_directory=$1
    local existing_entry

    [[ -n "$requested_directory" ]] ||
        fail "Empty results directory"

    [[ ! -L "$requested_directory" ]] ||
        fail "The results directory must not be a symbolic link"

    mkdir -p -- "$requested_directory"

    results_directory=$(realpath -e -- "$requested_directory")

    [[ -d "$results_directory" ]] ||
        fail "Invalid results directory"

    existing_entry=$(
        find "$results_directory" -mindepth 1 -maxdepth 1 -print -quit
    )

    if [[ -n "$existing_entry" || ! -O "$results_directory" ]]; then
        results_directory=$(mktemp -d "$results_directory/run.XXXXXXXXXX")
    elif [[ "$(stat -c '%a' "$results_directory")" != 700 ]]; then
        results_directory=$(mktemp -d "$results_directory/run.XXXXXXXXXX")
    fi

    environment_report="$results_directory/env_system.txt"
    cryptsetup_report="$results_directory/cryptsetup_benchmark.txt"
    summary_report="$results_directory/summary.txt"

    printf '[INFO] Results directory: %s\n' "$results_directory"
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

    [[ "$backing_file" == "$image_path" ]]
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

resources_released()
{
    [[ ! -e "$mapper_path" && ! -L "$mapper_path" ]] || return 1
    [[ -z "$(mapper_block)" ]] || return 1
    [[ -z "$(owned_loops)" ]] || return 1

    return 0
}

wait_for_release()
{
    local attempt

    udevadm settle --timeout=10 || return 1

    for attempt in {1..30}; do
        if resources_released; then
            return 0
        fi

        sleep 0.1
    done

    return 1
}

unmount_volume()
{
    local status=0

    [[ -d "$mount_directory" ]] || return 0

    mountpoint -q "$mount_directory" || status=$?

    case "$status" in
        0)
            umount -- "$mount_directory"
            ;;
        32)
            return 0
            ;;
        *)
            return 1
            ;;
    esac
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

release_configuration()
{
    unmount_volume || return 1

    udevadm settle --timeout=10 || return 1

    release_mapper || return 1
    release_loops || return 1

    wait_for_release || return 1

    if [[ -e "$image_path" || -L "$image_path" ]]; then
        [[ -f "$image_path" && ! -L "$image_path" ]] || return 1

        rm -- "$image_path" || return 1
    fi

    return 0
}

cleanup()
{
    local status=$?

    trap - EXIT
    trap '' INT TERM HUP

    set +e

    if ! release_configuration; then
        printf '[FAIL] Unable to release benchmark resources safely\n' >&2
        printf '[FAIL] Temporary directory preserved: %s\n' "$working_directory" >&2
        exit 1
    fi

    if ! rm -rf --one-file-system -- "$working_directory"; then
        printf '[FAIL] Unable to remove temporary directory\n' >&2
        exit 1
    fi

    if (( status == 0 )); then
        printf '\n[OK] Benchmark completed\n'
        printf '[OK] Results: %s\n' "$results_directory"
    fi

    exit "$status"
}

initialize_environment()
{
    working_directory=$(mktemp -d /var/tmp/vdcrypt-benchmark.XXXXXXXXXX)

    mapper_name="vdcryptbench${working_directory##*.}"
    mapper_path="/dev/mapper/$mapper_name"

    image_path="$working_directory/benchmark.img"
    mount_directory="$working_directory/mount"
    workload_path="$mount_directory/workload.bin"

    trap cleanup EXIT
    trap 'exit 130' INT
    trap 'exit 143' TERM
    trap 'exit 129' HUP

    mkdir -m 0700 "$mount_directory"

    resources_released ||
        fail "The benchmark mapper name is already in use"

    benchmark_passphrase=$(cat /proc/sys/kernel/random/uuid)
}

record_environment()
{
    step "Collecting system information"

    {
        printf '=== DATE ===\n'
        date --iso-8601=seconds

        printf '\n=== KERNEL ===\n'
        uname -r

        printf '\n=== CRYPTSETUP ===\n'
        cryptsetup --version

        printf '\n=== VDCRYPT ===\n'
        vdcrypt --version

        printf '\n=== FIO ===\n'
        fio --version

        printf '\n=== CPU AES ===\n'
        lscpu | grep -i aes || printf 'AES flags not detected\n'

        printf '\n=== CPU ===\n'
        lscpu

        printf '\n=== BACKING FILESYSTEM ===\n'
        findmnt -T "$working_directory" -o SOURCE,FSTYPE,OPTIONS

        printf '\n=== PROC CRYPTO ===\n'
        cat /proc/crypto
    } > "$environment_report"
}

record_cryptsetup_benchmark()
{
    step "Running cryptsetup benchmark"

    cryptsetup benchmark > "$cryptsetup_report" 2>&1 ||
        fail "cryptsetup benchmark failed"

    [[ -s "$cryptsetup_report" ]] ||
        fail "The cryptsetup benchmark report is empty"
}

initialize_summary()
{
    {
        printf 'vdcrypt storage benchmark\n'
        printf 'Image size: 512 MiB\n'
        printf 'Workload size: 256 MiB\n'
        printf 'Filesystem: ext4\n'
        printf 'Engine: libaio\n'
        printf 'Direct I/O: enabled\n'
        printf 'Jobs: 1\n'
        printf 'Sequential queue depth: 1\n'
        printf 'Random queue depth: 16\n'
        printf 'Bandwidth: decimal MB/s\n'
        printf 'Latency: mean total latency in microseconds\n'
        printf 'Encrypted volumes: LUKS2 with PBKDF2\n\n'

        printf '%-28s %-12s %-6s %5s %14s %14s %16s\n' \
            Configuration Operation Block Depth MB_per_second IOPS Latency_us

        printf '%s\n' \
            '------------------------------------------------------------------------------------------------------'
    } > "$summary_report"
}

assert_mounted()
{
    local expected_device=$1
    local actual_device

    mountpoint -q "$mount_directory" ||
        fail "The benchmark filesystem is not mounted"

    actual_device=$(findmnt -rn -M "$mount_directory" -o SOURCE)

    [[ "$actual_device" -ef "$expected_device" ]] ||
        fail "Unexpected benchmark mount source"

    [[ "$(findmnt -rn -M "$mount_directory" -o FSTYPE)" == ext4 ]] ||
        fail "The benchmark filesystem is not ext4"
}

prepare_baseline()
{
    local loop_device

    step "Preparing unencrypted loop and ext4 baseline"

    fallocate -l 512M "$image_path"

    loop_device=$(losetup --find --show --nooverlap -- "$image_path")

    owned_loop "${loop_device##*/}" ||
        fail "Unexpected baseline loop device"

    mkfs.ext4 -F -q "$loop_device"

    mount -t ext4 "$loop_device" "$mount_directory"

    assert_mounted "$loop_device"
}

create_encrypted_volume()
{
    local cipher=$1
    local mode=$2
    local key_bits=$3
    local sector_size=$4

    vdcrypt create \
        --image "$image_path" \
        --mapper "$mapper_name" \
        --size 512 \
        --cipher "$cipher" \
        --cipher-mode "$mode" \
        --key-bits "$key_bits" \
        --sector-size "$sector_size" \
        --kdf pbkdf2 \
        <<< "$benchmark_passphrase" || return 1

    vdcrypt open \
        "$image_path" \
        --mapper "$mapper_name" \
        --mount "$mount_directory" \
        <<< "$benchmark_passphrase" || return 1

    return 0
}

check_volume_profile()
{
    local cipher=$1
    local mode=$2
    local key_bits=$3
    local sector_size=$4
    local information_file="$results_directory/${configuration}_info.txt"

    assert_mounted "$mapper_path"

    owned_mapper "$(mapper_block)" ||
        fail "The encrypted mapper does not belong to this benchmark"

    vdcrypt info "$image_path" > "$information_file"

    grep -Eq "^Cipher:[[:space:]]+$cipher$" "$information_file" ||
        fail "Unexpected cipher"

    grep -Eq "^Cipher mode:[[:space:]]+$mode$" "$information_file" ||
        fail "Unexpected cipher mode"

    grep -Eq "^Key size:[[:space:]]+$key_bits bits$" "$information_file" ||
        fail "Unexpected key size"

    grep -Eq "^Sector size:[[:space:]]+$sector_size bytes$" "$information_file" ||
        fail "Unexpected sector size"

    grep -Eq '^KDF:[[:space:]]+pbkdf2$' "$information_file" ||
        fail "Unexpected key derivation function"
}

prepare_workload()
{
    [[ "$(stat -c '%s' "$image_path")" == 536870912 ]] ||
        fail "The image size differs from 512 MiB"

    mountpoint -q "$mount_directory" ||
        fail "The benchmark mount point is inactive"

    dd if=/dev/zero \
        of="$workload_path" \
        bs=1M count=256 \
        oflag=direct \
        conv=fsync \
        status=none

    [[ "$(stat -c '%s' "$workload_path")" == 268435456 ]] ||
        fail "The workload size differs from 256 MiB"
}

extract_metrics()
{
    local report=$1
    local direction=$2

    jq -er --arg direction "$direction" '
        if (.jobs | length) != 1 then
            error("Expected exactly one fio job")
        else
            .jobs[0]
        end
        | if .error != 0 then
            error("fio job reported an error")
        else
            .[$direction]
        end
        | if .io_bytes != 268435456 then
            error("Incomplete fio workload")
        else
            .
        end
        | if (.bw_bytes | type) != "number"
             or (.iops | type) != "number"
             or (.lat_ns.mean | type) != "number" then
            error("Missing fio metrics")
        else
            .
        end
        | if .bw_bytes <= 0 or .iops <= 0 or .lat_ns.mean <= 0 then
            error("Invalid fio metrics")
        else
            .
        end
        | [
            (.bw_bytes / 1000000),
            .iops,
            (.lat_ns.mean / 1000)
        ]
        | @tsv
    ' "$report"
}

append_metrics()
{
    local operation=$1
    local block_size=$2
    local depth=$3
    local report=$4
    local direction
    local metrics
    local bandwidth
    local operations
    local latency

    case "$operation" in
        read|randread)
            direction=read
            ;;
        write|randwrite)
            direction=write
            ;;
        *)
            fail "Unknown fio operation"
            ;;
    esac

    metrics=$(extract_metrics "$report" "$direction")

    IFS=$'\t' read -r bandwidth operations latency <<< "$metrics"

    printf '%-28s %-12s %-6s %5d %14.2f %14.2f %16.3f\n' \
        "$configuration" "$operation" "$block_size" "$depth" \
        "$bandwidth" "$operations" "$latency" >> "$summary_report"
}

run_fio()
{
    local operation=$1
    local block_size=$2
    local depth=$3
    local job_name="${configuration}_${operation}_${block_size}"
    local report="$results_directory/${job_name}.json"
    local error_report="$results_directory/${job_name}.stderr"

    printf '[FIO] %-28s %-12s %-6s depth=%s\n' \
        "$configuration" "$operation" "$block_size" "$depth"

    mountpoint -q "$mount_directory" ||
        fail "The benchmark mount point became inactive"

    fio \
        --name="$job_name" \
        --filename="$workload_path" \
        --size=256M \
        --rw="$operation" \
        --bs="$block_size" \
        --direct=1 \
        --ioengine=libaio \
        --iodepth="$depth" \
        --numjobs=1 \
        --group_reporting=1 \
        --allow_file_create=0 \
        --fallocate=none \
        --randrepeat=1 \
        --randseed=20261219 \
        --invalidate=1 \
        --end_fsync=1 \
        --eta=never \
        --output-format=json \
        --output="$report" \
        2> "$error_report" ||
        fail "fio failed for $job_name"

    [[ -s "$report" ]] ||
        fail "Empty fio report for $job_name"

    append_metrics "$operation" "$block_size" "$depth" "$report"
}

measure_configuration()
{
    step "Measuring $configuration"

    prepare_workload

    run_fio write 1M 1
    run_fio read 1M 1
    run_fio randwrite 4k 16
    run_fio randread 4k 16

    printf '\n' >> "$summary_report"
}

finish_configuration()
{
    step "Releasing $configuration"

    if [[ "$configuration" != baseline ]]; then
        vdcrypt close \
            "$image_path" \
            --mapper "$mapper_name" \
            --mount "$mount_directory"

        wait_for_release ||
            fail "vdcrypt left active benchmark devices"
    fi

    release_configuration ||
        fail "Unable to release benchmark resources"

    [[ ! -e "$image_path" ]] ||
        fail "The previous benchmark image still exists"

    printf '[OK] %s completed\n' "$configuration"
}

run_baseline()
{
    configuration=baseline

    prepare_baseline
    measure_configuration
    finish_configuration
}

run_encrypted_configuration()
{
    local cipher=$1
    local mode=$2
    local key_bits=$3
    local sector_size=$4
    local setup_report="$results_directory/${configuration}_setup.txt"

    step "Preparing $configuration"

    create_encrypted_volume "$cipher" "$mode" "$key_bits" "$sector_size" \
        > "$setup_report" 2>&1 ||
        fail "Unable to prepare $configuration"

    check_volume_profile "$cipher" "$mode" "$key_bits" "$sector_size"

    measure_configuration
    finish_configuration
}

native_cipher_probe()
{
    local cipher_specification=$1
    local key_bits=$2
    local loop_device

    fallocate -l 512M "$image_path" || return 2

    loop_device=$(losetup --find --show --nooverlap -- "$image_path") ||
        return 2

    owned_loop "${loop_device##*/}" || return 2

    printf '%s' "$benchmark_passphrase" |
        cryptsetup luksFormat \
            --type luks2 \
            --batch-mode \
            --cipher "$cipher_specification" \
            --key-size "$key_bits" \
            --sector-size 4096 \
            --pbkdf pbkdf2 \
            --key-file=- \
            "$loop_device" || return 1

    printf '%s' "$benchmark_passphrase" |
        cryptsetup open \
            --type luks2 \
            --key-file=- \
            "$loop_device" \
            "$mapper_name" || return 1

    return 0
}

check_optional_cipher()
{
    local probe_report="$results_directory/chacha20_probe.txt"
    local control_report="$results_directory/chacha20_control.txt"
    local probe_status=0

    native_cipher_probe chacha20-plain64 256 \
        > "$probe_report" 2>&1 || probe_status=$?

    release_configuration ||
        fail "Unable to release ChaCha20 probe resources"

    if (( probe_status == 0 )); then
        fail "Native ChaCha20 works but vdcrypt failed"
    fi

    (( probe_status == 1 )) ||
        fail "Unable to prepare the ChaCha20 capability probe"

    native_cipher_probe aes-xts-plain64 512 \
        > "$control_report" 2>&1 ||
        fail "The AES control probe failed"

    release_configuration ||
        fail "Unable to release AES control probe resources"

    printf '%s\n' \
        'SKIP chacha20-plain64-4096: unavailable through native LUKS2 on this VM.' \
        'The AES-XTS control probe succeeded.' \
        'See chacha20_probe.txt and chacha20_control.txt.' \
        >> "$summary_report"

    printf '[SKIP] ChaCha20 is unavailable through native LUKS2\n'
}

run_optional_chacha20()
{
    local setup_report

    configuration=chacha20-plain64-4096
    setup_report="$results_directory/${configuration}_setup.txt"

    step "Preparing $configuration"

    if create_encrypted_volume chacha20 plain64 256 4096 \
        > "$setup_report" 2>&1
    then
        check_volume_profile chacha20 plain64 256 4096

        measure_configuration
        finish_configuration

        return 0
    fi

    release_configuration ||
        fail "Unable to release failed ChaCha20 configuration"

    check_optional_cipher
}

run_measurements()
{
    run_baseline

    configuration=aes-xts-512
    run_encrypted_configuration aes xts-plain64 512 512

    configuration=aes-xts-4096
    run_encrypted_configuration aes xts-plain64 512 4096

    configuration=aes-cbc-essiv-4096
    run_encrypted_configuration aes cbc-essiv:sha256 256 4096

    run_optional_chacha20
}

main()
{
    (( $# <= 1 )) ||
        fail "Usage: run_benchmarks.sh [results-directory]"

    check_requirements

    prepare_results "${1:-/tmp/vdcrypt-bench-results}"

    initialize_environment

    record_environment
    record_cryptsetup_benchmark
    initialize_summary

    run_measurements

    wait_for_release ||
        fail "Benchmark devices remain active"

    printf '\n'
    cat "$summary_report"
}

main "$@"
#!/bin/sh
set -eu

ROOT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT_DIR"

make

echo
echo "===== CPU Scheduling Sample ====="
./build/oslab sched data/scheduler_sample.txt

echo
echo "===== CPU Scheduling Idle Sample ====="
./build/oslab sched data/scheduler_idle_sample.txt

echo
echo "===== Dynamic Partition Allocation ====="
./build/oslab partition data/partition_sample.txt

echo
echo "===== Page Replacement Sample ====="
./build/oslab page data/page_sample.txt

echo
echo "===== Page Replacement 4 Frames Sample ====="
./build/oslab page data/page_sample_4frames.txt

echo
echo "===== Producer Consumer ====="
./build/oslab sync_pc

echo
echo "===== Readers Writers ====="
./build/oslab sync_rw

echo
echo "===== Simple File System ====="
./build/oslab fs data/fs_script.txt

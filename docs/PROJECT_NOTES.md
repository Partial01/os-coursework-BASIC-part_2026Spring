**SPECIAL NOTE**: This code is ONLY intended to be used as the BASIC part in the OS(Operating System) coursework/project during 2026 Spring semester of SCUT for demonstration.

# Project Notes

This repository implements course-design level simulations rather than kernel-level mechanisms.

- Scheduling algorithms operate on input process records and calculate classic timing metrics.
- Dynamic partition allocation uses an in-memory partition table and coalesces adjacent free blocks.
- Page replacement simulates frame contents for each reference.
- Synchronization demos use real POSIX threads, mutexes, and semaphores.
- The file-system module stores metadata and data blocks in a normal binary image, but manages allocation itself through a bitmap and file table.

The code is intentionally small and direct so that each operating-system concept is visible in the source.

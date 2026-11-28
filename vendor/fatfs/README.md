FatFs R0.15 patch 1, copied from the user's omega-de-kernel/source/ff15.
Upstream copyright and permissive license are retained in each source file.
Configuration: writable FAT/exFAT, static LFN (95 characters), CP437, one
512-byte sector cache, no formatted-string API, fixed timestamp (no RTC calls).
The low-level disk adapter is in src/de_sd.c. Filesystem globals live in EWRAM.

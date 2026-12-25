# Hatanashi package report

**Result: PASS**

- Commit: e6e43fcc0d54833d64ece64b333e42b94174c1a5, 0 uncommitted files (read when BuildCookRun started)
- Target: Mac arm64, Development
- Machine: Apple M4 Pro (Mac16,11), 64 GB, macOS 27.0.1
- Started (UTC): 2026-12-25 07:42:02
- Engine: 5.8.4 at /Users/Shared/Epic Games/UE_5.8
- Game binary: Dist/Mac-Development/Hatanashi.app/Contents/MacOS/Hatanashi, arm64, SHA-256 ac8f0df77a39f9d2b9ca893344e4db2576e71c11cd591c638c4ea65b0a54a920

| Step | Result | Detail | Seconds |
|---|---|---|---|
| doctor | PASS | no failures, 2 warnings | 1.1 |
| core tests | PASS | 435 tests | 435.2 |
| data check | PASS | data: PASS, 0 errors, 0 warnings | 0.3 |
| licence check | PASS | licences: PASS, 6200 binary files, 0 errors | 0.3 |
| editor build | PASS | exit code 0 | 4.2 |
| boot map | PASS | already present | 0.0 |
| package | PASS | exit code 0 | 185.5 |
| smoke test | PASS | the packaged game reported HATA_SMOKE PASS and sent a picture that is not a single colour | 19.0 |
| flow check | PASS | PASS 782 steps, 840.1 s | 39.9 |
| autoplay | NOT RUN | not asked for, see --autoplay | |

What the packaged game drew, reduced to at most 320 pixels in width:


The smoke test covers start-up, one picture, data loading and one save round trip. It says nothing about full levels, bosses or frame rate.

```
OK    Unreal Engine      5.8.4 (CL 58902052) at /Users/Shared/Epic Games/UE_5.8
WARN  macOS              27.0.1 on Apple Silicon, newer than the macOS 15 that Epic recommends for 5.8
WARN  Xcode              27.3.0 is newer than anything Epic lists for 5.8, support unknown; accepted by Apple_SDK.json
                         -> engine 5.8.4 or later is needed on macOS 27; if the build fails, install Xcode 26.1.1, or 26.6 on macOS 27, next to this one (Apple sign-in needed) and set DEVELOPER_DIR to its Contents/Developer
OK    Metal toolchain    Apple metal version 32023.928 (metalfe-32023.928.1)
OK    Python             3.9.6
OK    Disk space         6783 GB free (our thresholds: 60 GB to build, 150 GB to be comfortable)
OK    Git LFS            git-lfs/3.8.1
OK    CMake              cmake version 4.5.2
doctor: 6 OK, 2 WARN, 0 FAIL
```

Logs: Dist/Reports/20261225T074202Z-Mac-Development-logs

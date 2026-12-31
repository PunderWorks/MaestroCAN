// version.h
// The firmware version, reported in GetNodeInfo through the app descriptor.
// Bump it here for every release. 0.0.0: nothing released yet.
#pragma once

#define FIRMWARE_MAJOR 0
#define FIRMWARE_MINOR 0
#define FIRMWARE_PATCH 0

// The board revisions this firmware runs on: V1.0.
#define HW_MAJOR 1
#define HW_MINOR_MIN 0
#define HW_MINOR_MAX 0

// The git commit, from scripts/firmware/git_version.py (0 when unknown).
#if __has_include("mcan_git.h")
#include "mcan_git.h"
#endif
#ifndef MCAN_VCS_COMMIT
#define MCAN_VCS_COMMIT 0
#endif

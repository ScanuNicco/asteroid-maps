// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/// Development tool: with $MAPS_PROFILE set to a file name, SIGUSR2 starts sampling where CPU time goes, and the next
/// one writes the samples to the file. See tools/profile.sh.
void InitProfiler();

/*
 * aead_version_string() -- the linked library's version string.
 *
 * The contract in aead_version.h says this returns AEAD_VERSION_STRING, i.e.
 * "1.0.0", with static storage.  It previously returned "aead 0.0.0" because
 * this translation unit started life as a build-system placeholder; the smoke
 * test had pinned the placeholder value, so the mismatch survived.
 *
 * The value is now taken from the public header rather than restated, so it
 * cannot drift from AEAD_VERSION_MAJOR/MINOR/PATCH again.
 *
 * Copyright waived (CC0-1.0).
 */
#include <aead/aead_version.h>

const char *aead_version_string(void)
{
    return AEAD_VERSION_STRING;
}

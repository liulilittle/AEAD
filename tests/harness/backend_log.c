#include "backend_log.h"

#include <string.h>

static char g_names[AEAD_BACKEND_SLOTS][AEAD_BACKEND_NAME_MAX];
static unsigned g_distinct;
static unsigned g_calls;
static char g_last[AEAD_BACKEND_NAME_MAX];
static int g_have_last;

/* Bounded copy with explicit NUL termination; avoids -Wstringop-truncation. */
static void copy_name(char *dst, const char *src)
{
    size_t n = strlen(src);
    size_t cap = (size_t)AEAD_BACKEND_NAME_MAX - 1u;

    if (n > cap) {
        n = cap;
    }
    if (n > 0u) {
        memcpy(dst, src, n);
    }
    dst[n] = '\0';
}

void aead_backend_report(const char *name)
{
    unsigned i;

    if (name == NULL) {
        name = "(null)";
    }

    g_calls++;

    copy_name(g_last, name);
    g_have_last = 1;

    for (i = 0; i < g_distinct; i++) {
        if (strcmp(g_names[i], g_last) == 0) {
            return;
        }
    }
    if (g_distinct < AEAD_BACKEND_SLOTS) {
        copy_name(g_names[g_distinct], g_last);
        g_distinct++;
    }
}

const char *aead_backend_last(void)
{
    return g_have_last ? g_last : NULL;
}

unsigned aead_backend_calls(void)
{
    return g_calls;
}

unsigned aead_backend_distinct_count(void)
{
    return g_distinct;
}

const char *aead_backend_distinct(unsigned index)
{
    if (index >= g_distinct) {
        return NULL;
    }
    return g_names[index];
}

void aead_backend_reset(void)
{
    g_distinct = 0;
    g_calls = 0;
    g_have_last = 0;
    g_last[0] = '\0';
}

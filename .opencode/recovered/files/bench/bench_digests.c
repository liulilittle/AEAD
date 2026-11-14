












































































































































































































































        if (strncmp(line, "digests-soft\t", 13u) != 0) {
            continue;
        }
        tab1 = strchr(line, '\t');
        if (tab1 == NULL) {
            continue;
        }
        tab2 = strchr(tab1 + 1, '\t');
        if (tab2 == NULL) {
            continue;
        }
        *tab1 = '\0';
        *tab2 = '\0';
        rest = tab2 + 1;
        if (g_soft_count >= SOFT_ENTRIES_MAX) {
            break;
        }
        name_len = strlen(line + 13);
        if (name_len >= sizeof(g_soft[0].name)) {
            name_len = sizeof(g_soft[0].name) - 1u;
        }
        memcpy(g_soft[g_soft_count].name, line + 13, name_len);
        g_soft[g_soft_count].name[name_len] = '\0';
        g_soft[g_soft_count].len = (size_t)strtoul(rest, NULL, 10);
        {
            /*
             * The child ran with AEAD_DIGEST_BACKEND=soft, so ITS `ours_min`
             * IS the portable measurement -- it reports soft_min = -1 for the
             * same reason the parent does (there is no grandchild).  Read











































































































































































aead_status aead_rc4_multi_xor_neon(aead_rc4_stream *streams, size_t nstreams,
                                     size_t len)
{
    size_t k;

    if (nstreams == 0u) {
        return AEAD_OK;
    }
    if (streams == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    for (k = 0u; k < nstreams; k++) {
        if (streams[k].s == NULL || streams[k].in == NULL ||
            streams[k].out == NULL) {
            return AEAD_ERR_NULL_PTR;
        }
        if (streams[k].in != streams[k].out &&
            aead_ranges_overlap(streams[k].in, len, streams[k].out, len) !=
                0) {
            return AEAD_ERR_OVERLAP;
        }
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    k = 0u;

    for (; k + 8u <= nstreams; k += 8u) {
        uint8_t *s0 = streams[k + 0u].s;

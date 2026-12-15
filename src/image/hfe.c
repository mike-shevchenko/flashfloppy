/*
 * hfe.c
 * 
 * HxC Floppy Emulator (HFE) image files.
 * 
 * Written & released by Keir Fraser <keir.xen@gmail.com>
 * 
 * This is free and unencumbered software released into the public domain.
 * See the file COPYING for more details, or visit <http://unlicense.org>.
 */

/* NB. Fields are little endian. */
struct disk_header {
    char sig[8];
    uint8_t formatrevision;
    uint8_t nr_tracks, nr_sides;
    uint8_t track_encoding;
    uint16_t bitrate; /* kB/s, approx */
    uint16_t rpm; /* unused, can be zero */
    uint8_t interface_mode;
    uint8_t rsvd; /* set to 1? */
    uint16_t track_list_offset;
    /* from here can write 0xff to end of block... */
    uint8_t write_allowed;
    uint8_t single_step;
    uint8_t t0s0_altencoding, t0s0_encoding;
    uint8_t t0s1_altencoding, t0s1_encoding;
};

/* track_encoding */
enum {
    ENC_ISOIBM_MFM,
    ENC_Amiga_MFM,
    ENC_ISOIBM_FM,
    ENC_Emu_FM,
    ENC_AppleII_GCR1 = 6,
    ENC_AppleII_GCR2 = 7,
    ENC_Unknown = 0xff
};

/* interface_mode */
enum {
    IFM_IBMPC_DD,
    IFM_IBMPC_HD,
    IFM_AtariST_DD,
    IFM_AtariST_HD,
    IFM_Amiga_DD,
    IFM_Amiga_HD,
    IFM_CPC_DD,
    IFM_GenericShugart_DD,
    IFM_IBMPC_ED,
    IFM_MSX2_DD,
    IFM_C64_DD,
    IFM_EmuShugart_DD,
    IFM_S950_DD,
    IFM_S950_HD,
    IFM_Disable = 0xfe
};

struct track_header {
    uint16_t offset;
    uint16_t len;
};

/* HFEv3 opcodes. Bit order is reversed to match raw HFE bit order. */
enum {
    OP_Nop      = 0x0f, /* Nop */
    OP_Index    = 0x8f, /* Index mark */
    OP_Bitrate  = 0x4f, /* +1 byte: new bitrate */
    OP_SkipBits = 0xcf, /* +1 byte: skip 1-7 bits in following byte */
    OP_Rand     = 0x2f  /* Random byte (or bits, if following OP_skip) */
};

static void hfe_seek_track(struct image *im, uint16_t track);
#if TARGET_SUPPORTS_APPLE2
static void hfe_share_map(struct image *im);
#endif

static const struct image_handler hfe_image_handler;

const struct image_handler *hfe_open(struct image *im)
{
    struct disk_header dhdr;
    uint16_t bitrate;

    F_read(&im->fp, &dhdr, sizeof(dhdr), NULL);
    if (!strncmp(dhdr.sig, "HXCHFEV3", sizeof(dhdr.sig))) {
        if (dhdr.formatrevision > 0)
            return NULL;
        im->hfe.is_v3 = TRUE;
    } else if (!strncmp(dhdr.sig, "HXCPICFE", sizeof(dhdr.sig))) {
        if (dhdr.formatrevision > 1)
            return NULL;
        im->hfe.is_v3 = FALSE;
    } else {
        return NULL;
    }

    /* Sanity-check the header fields. */
    bitrate = le16toh(dhdr.bitrate);
    if ((dhdr.nr_tracks == 0)
        || (dhdr.nr_sides < 1) || (dhdr.nr_sides > 2)
        || (bitrate == 0)) {
        return NULL;
    }

    im->hfe.double_step = (ff_cfg.hfe_step ? (ff_cfg.hfe_step == 2)
                           : !dhdr.single_step);
    im->hfe.tlut_base = le16toh(dhdr.track_list_offset);
    im->nr_cyls = dhdr.nr_tracks;
    im->step = im->hfe.double_step ? 2 : 1;
    im->nr_sides = dhdr.nr_sides;
    im->write_bc_ticks = sampleclk_us(500) / bitrate;
    im->ticks_per_cell = im->write_bc_ticks * 16;
    im->sync = SYNC_none;

    ASSERT(8*512 <= im->bufs.read_data.len);
    volume_cache_init(im->bufs.read_data.p + 8*512,
                      im->bufs.read_data.p + im->bufs.read_data.len);
    if (im->bufs.read_data.len < (64*1024))
        volume_cache_metadata_only(&im->fp);

    /* Get an initial value for ticks per revolution. */
    hfe_seek_track(im, 0);

#if TARGET_SUPPORTS_APPLE2
    if (apple2_mode) {
        /* An Apple2 host reads GCR and nothing else. An image whose header
         * names another encoding is refused rather than served as noise. */
        switch (dhdr.track_encoding) {
        case ENC_Unknown:
        case ENC_AppleII_GCR1:
        case ENC_AppleII_GCR2:
            break;
        default:
            printk("HFE unfit: non-GCR\n");
            return NULL;
        }
    } else
#endif
    {
        /* A Shugart host reads anything *but* Apple II GCR. */
        switch (dhdr.track_encoding) {
        case ENC_AppleII_GCR1:
        case ENC_AppleII_GCR2:
            printk("HFE unfit: GCR\n");
            return NULL;
        default:
            break;
        }
    }

#if TARGET_SUPPORTS_APPLE2
    if (apple2_mode && !im->hfe.is_v3 && (im->bufs.write_bc.len <= 8*1024))
        hfe_share_map(im);
#endif
    return &hfe_image_handler;
}

static void hfe_seek_track(struct image *im, uint16_t track)
{
    struct track_header thdr;

    F_lseek(&im->fp, im->hfe.tlut_base*512 + (track/2)*4);
    F_read(&im->fp, &thdr, sizeof(thdr), NULL);

    im->hfe.trk_off = le16toh(thdr.offset);
    im->hfe.trk_len = le16toh(thdr.len) / 2;
    im->tracklen_bc = im->hfe.trk_len * 8;
    if (im->hfe.is_v3 && im->tracklen_ticks) {
        /* Opcodes in v3 make it difficult to predict the track's length. Keep
         * the previous track's value since this isn't the first seek. */
    } else if (!im->hfe.is_v3 && ff_cfg.hfe_rpm) {
        im->stk_per_rev = ((uint32_t)stk_ms(200) * 300) / ff_cfg.hfe_rpm;
        im->ticks_per_cell = ((sampleclk_stk(im->stk_per_rev) * 16u)
                              / im->tracklen_bc);
        im->write_bc_ticks = im->ticks_per_cell / 16;
    } else {
        im->tracklen_ticks = im->tracklen_bc * im->ticks_per_cell;
        im->stk_per_rev = stk_sampleclk(im->tracklen_ticks / 16);
    }

    im->cur_track = track;
    im->hfe.field_map_valid = im->hfe.shared_map_valid;
}

#if TARGET_SUPPORTS_APPLE2
#define HFE_NO_FIELD (~0u)

static void hfe_map_track(struct image *im)
{
    uint8_t *buf = (uint8_t *)im->bufs.write_data.p;
    unsigned int sec, off;
    uint32_t nib_count = 0, address_cell = 0, address_nibbles = 0;
    int cur = -1;
    bool_t have_address = FALSE;
    uint8_t acc = 0, nbits = 0, odd = 0, prev0 = 0, prev1 = 0;

    for (sec = 0; sec < 16; sec++)
        im->hfe.addr_off[sec] = im->hfe.data_off[sec] = HFE_NO_FIELD;
    im->hfe.field_map_valid = FALSE;
    im->hfe.write_sector = HFE_NO_FIELD;

    for (off = 0; off < im->hfe.trk_len;) {
        /* Keep the volume cache above the first 4 KB intact. */
        unsigned int nr_blocks = min_t(unsigned int,
            im->bufs.write_data.len / 512, 8);
        unsigned int block;

        nr_blocks = min_t(unsigned int, nr_blocks,
            (im->hfe.trk_len - off + 255) / 256);

        F_lseek(&im->fp, im->hfe.trk_off * 512 + off * 2);
        F_read(&im->fp, buf, nr_blocks * 512, NULL);
        for (block = 0; block < nr_blocks; block++) {
            unsigned int nr = min_t(unsigned int, 256, im->hfe.trk_len - off);
            unsigned int i, j;
            const uint8_t *cells = buf + block * 512
                + (im->cur_track & 1) * 256;

            for (i = 0; i < nr; i++) {
                for (j = 0; j < 4; j++) {
                    uint32_t cell = (off + i) * 8 + j * 2;
                    uint8_t pair = (cells[i] >> (j * 2)) & 3;
                    uint8_t bit = pair != 0;

                    if (!nbits && !bit)
                        continue;
                    acc = (acc << 1) | bit;
                    if (++nbits < 8)
                        continue;
                    if (have_address && (nib_count == address_nibbles + 5))
                        odd = acc;
                    if (have_address && (nib_count == address_nibbles + 6)) {
                        cur = ((odd << 1) | 1) & acc & 15;
                        if (im->hfe.addr_off[cur] == HFE_NO_FIELD)
                            im->hfe.addr_off[cur] = address_cell;
                        have_address = FALSE;
                    }
                    if ((prev0 == 0xd5) && (prev1 == 0xaa)) {
                        if (acc == 0x96) {
                            address_cell = cell - 46;
                            address_nibbles = nib_count;
                            have_address = TRUE;
                        } else if ((acc == 0xad) && (cur >= 0)
                                   && (im->hfe.data_off[cur] == HFE_NO_FIELD)) {
                            im->hfe.data_off[cur] = cell - 46;
                        }
                    }
                    prev0 = prev1;
                    prev1 = acc;
                    nib_count++;
                    acc = nbits = 0;
                }
            }
            }
            off += nr;
        }
    }

    for (sec = 0; sec < 16; sec++) {
        if ((im->hfe.addr_off[sec] == HFE_NO_FIELD)
            || (im->hfe.data_off[sec] == HFE_NO_FIELD))
            return;
    }
    im->hfe.field_map_valid = TRUE;
}

static void hfe_share_map(struct image *im)
{
    static uint32_t addr[16], data[16];
    unsigned int track;
    bool_t same = TRUE;

    hfe_map_track(im);
    if (!im->hfe.field_map_valid)
        return;
    memcpy(addr, im->hfe.addr_off, sizeof(addr));
    memcpy(data, im->hfe.data_off, sizeof(data));
    for (track = 1; track < im->nr_cyls; track++) {
        hfe_seek_track(im, track * 2);
        hfe_map_track(im);
        if (!im->hfe.field_map_valid
            || memcmp(addr, im->hfe.addr_off, sizeof(addr))
            || memcmp(data, im->hfe.data_off, sizeof(data))) {
            same = FALSE;
            break;
        }
    }
    if (same) {
        memcpy(im->hfe.addr_off, addr, sizeof(addr));
        memcpy(im->hfe.data_off, data, sizeof(data));
        im->hfe.shared_map_valid = TRUE;
    }
    hfe_seek_track(im, 0);
}
#endif

static void hfe_setup_track(
    struct image *im, uint16_t track, uint32_t *start_pos)
{
    struct image_buf *rd = &im->bufs.read_data;
    struct image_buf *bc = &im->bufs.read_bc;
    uint32_t start_ticks;
    uint8_t cyl = track >> (im->hfe.double_step ? 2 : 1);
    uint8_t side = track & (im->nr_sides - 1);

    track = cyl*2 + side;
    if (track != im->cur_track)
        hfe_seek_track(im, track);

    start_ticks = start_pos ? *start_pos : get_write(im, im->wr_cons)->start;

    im->cur_ticks = start_ticks * 16;
    im->cur_bc = udiv64((uint64_t)im->cur_ticks * im->tracklen_bc,
                        im->tracklen_ticks);
    if ((im->cur_ticks >= im->tracklen_ticks) ||
        (im->cur_bc >= im->tracklen_bc)) {
        im->cur_ticks = 0;
        im->cur_bc = 0;
    }
    im->ticks_since_flux = 0;

    rd->prod = rd->cons = 0;
    bc->prod = bc->cons = 0;

    /* Aggressively batch our reads at HD data rate, as that can be faster 
     * than some USB drives will serve up a single block.*/
    im->hfe.batch_secs = (im->write_bc_ticks > sampleclk_ns(1500)) ? 2 : 8;

    if (start_pos) {
        /* Read mode. */
        im->hfe.trk_pos = (im->cur_bc/8) & ~255;
#if TARGET_SUPPORTS_APPLE2
        if (apple2_mode && !im->hfe.is_v3 && !im->hfe.field_map_valid)
            hfe_map_track(im);
#endif
        image_read_track(im);
        bc->cons = im->cur_bc & 2047;
    } else {
        /* Write mode. */
        im->hfe.trk_pos = im->cur_bc / 8;
        if (im->hfe.is_v3) {
            /* Provide context to the write to avoid corrupting an opcode. */
            if ((im->hfe.trk_pos & 255) == 0 && im->hfe.trk_pos != 0)
                im->hfe.trk_pos--;
            else if ((im->hfe.trk_pos & 255) == 1)
                im->hfe.trk_pos = (im->hfe.trk_pos+1) % im->hfe.trk_len;
        }
        im->hfe.write.start = im->hfe.trk_pos;
        im->hfe.write.wrapped = FALSE;
        im->hfe.write_batch.len = 0;
        im->hfe.write_batch.dirty = FALSE;
#if TARGET_SUPPORTS_APPLE2
        if (apple2_mode) {
            if (!im->hfe.is_v3 && !im->hfe.field_map_valid)
                hfe_map_track(im);
            im->hfe.a2_write.start = im->cur_bc;
            im->hfe.a2_write.bc_start = im->bufs.write_bc.cons;
            im->hfe.a2_write.nr = 0;
            im->hfe.a2_write.acc = im->hfe.a2_write.nbits = 0;
            im->hfe.a2_write.lost = FALSE;
        }
#endif
    }
}

static bool_t hfe_read_track(struct image *im)
{
    struct image_buf *rd = &im->bufs.read_data;
    struct image_buf *bc = &im->bufs.read_bc;
    uint8_t *buf = rd->p;
    uint8_t *bc_b = bc->p;
    uint32_t bc_len, bc_mask, bc_space, bc_p, bc_c;
    unsigned int nr_sec;

    if (rd->prod == rd->cons) {
        nr_sec = min_t(unsigned int, im->hfe.batch_secs,
                       (im->hfe.trk_len+255 - im->hfe.trk_pos) / 256);
        F_lseek(&im->fp, im->hfe.trk_off * 512 + im->hfe.trk_pos * 2);
        F_read(&im->fp, buf, nr_sec*512, NULL);
        rd->cons = 0;
        rd->prod = nr_sec;
        im->hfe.trk_pos += nr_sec * 256;
        if (im->hfe.trk_pos >= im->hfe.trk_len)
            im->hfe.trk_pos = 0;
    }

    /* Fill the raw-bitcell ring buffer. */
    bc_p = bc->prod / 8;
    bc_c = bc->cons / 8;
    bc_len = bc->len;
    bc_mask = bc_len - 1;
    bc_space = bc_len - (uint16_t)(bc_p - bc_c);

    nr_sec = min_t(unsigned int, rd->prod - rd->cons, bc_space/256);
    if (nr_sec == 0)
        return FALSE;

    while (nr_sec--) {
        memcpy(&bc_b[bc_p & bc_mask],
               &buf[rd->cons*512 + (im->cur_track&1)*256],
               256);
        rd->cons++;
        bc_p += 256;
    }

    barrier();
    bc->prod = bc_p * 8;

    return TRUE;
}

static uint16_t hfe_rdata_flux(struct image *im, uint16_t *tbuf, uint16_t nr)
{
    struct image_buf *bc = &im->bufs.read_bc;
    uint8_t *bc_b = bc->p;
    uint32_t bc_c = bc->cons, bc_p = bc->prod, bc_mask = bc->len - 1;
    uint32_t ticks = im->ticks_since_flux;
    uint32_t ticks_per_cell = im->ticks_per_cell;
    uint32_t bit_off, todo = nr;
    uint8_t x;
    bool_t is_v3 = im->hfe.is_v3;

    while ((uint32_t)(bc_p - bc_c) >= 3*8) {

        if (im->cur_bc >= im->tracklen_bc) {
            /* Malformed HFE v3 file can trigger this assertion. Requires a
             * multi-byte opcode which extends beyond reported track length. */
            ASSERT(im->cur_bc == im->tracklen_bc);
            im->tracklen_ticks = im->cur_ticks;
            im->stk_per_rev = stk_sampleclk(im->tracklen_ticks / 16);
            im->cur_bc = im->cur_ticks = 0;
            /* Skip tail of current 256-byte block. */
            bc_c = (bc_c + 256*8-1) & ~(256*8-1);
            continue;
        }

        bit_off = bc_c % 8;
        x = bc_b[(bc_c/8) & bc_mask];
        bc_c += 8 - bit_off;
        im->cur_bc += 8 - bit_off;

        if (is_v3 && ((x & 0xf) == 0xf)) {
            /* V3 byte-aligned opcode processing. */
            switch (x) {
            case OP_Nop:
            case OP_Index:
            default:
                continue;
            case OP_Bitrate:
                x = _rbit32(bc_b[(bc_c/8) & bc_mask]) >> 24;
                im->ticks_per_cell = ticks_per_cell = 
                    (sampleclk_us(2) * 16 * x) / 72;
                im->write_bc_ticks = ticks_per_cell / 16;
                bc_c += 8;
                im->cur_bc += 8;
                continue;
            case OP_SkipBits:
                x = (_rbit32(bc_b[(bc_c/8) & bc_mask]) >> 24) & 7;
                bc_c += 8 + x;
                im->cur_bc += 8 + x;
                continue;
            case OP_Rand:
                x = rand();
                break;
            }
        }

        x >>= bit_off;
        im->cur_ticks += (8 - bit_off) * ticks_per_cell;
        while (bit_off < 8) {
            bit_off++;
            ticks += ticks_per_cell;
            if (x & 1) {
                *tbuf++ = (ticks >> 4) - 1;
                ticks &= 15;
                if (!--todo) {
                    bc_c -= 8 - bit_off;
                    im->cur_bc -= 8 - bit_off;
                    im->cur_ticks -= (8 - bit_off) * ticks_per_cell;
                    goto out;
                }
            }
            x >>= 1;
        }

        /* Subdivide a long flux gap to avoid overflowing the 16-bit timer.
         * This mishandles long No Flux Areas slightly, by regularly emitting
         * a flux-reversal pulse every 2^14 sampleclk ticks. */
        if (unlikely((ticks >> (15+4)) != 0)) {
            *tbuf++ = (1u << 14) - 1;
            ticks -= 1u << (14+4);
            if (!--todo)
                goto out;
        }

    }

out:
    bc->cons = bc_c;
    im->ticks_since_flux = ticks;
    return nr - todo;
}

#if TARGET_SUPPORTS_APPLE2
#define HFE_NIB_OFF 512
#define HFE_NIB_MAX (4*1024 - HFE_NIB_OFF)

static unsigned int hfe_field_len(const uint8_t *nib, unsigned int nr,
                                  unsigned int content)
{
    static const uint8_t epilogue[3] = { 0xde, 0xaa, 0xeb };
    unsigned int len = content;

    while ((len < content + 3) && (len < nr)
           && (nib[len] == epilogue[len - content]))
        len++;
    return len;
}

static unsigned int hfe_data_sector(struct image *im, uint32_t pos)
{
    unsigned int best = ~0u, distance = 512, sec;

    for (sec = 0; sec < 16; sec++) {
        uint32_t off = im->hfe.data_off[sec], delta;
        if (off == HFE_NO_FIELD)
            continue;
        delta = (off > pos) ? off - pos : pos - off;
        if (delta < distance) {
            best = sec;
            distance = delta;
        }
    }
    return best;
}

static void hfe_put_field(struct image *im, uint32_t cell_off,
                          const uint8_t *nib, unsigned int nr)
{
    uint8_t *out = (uint8_t *)im->bufs.write_data.p;
    uint32_t off = cell_off / 8;

    ASSERT(!(cell_off & 1));
    while (nr) {
        unsigned int count = min_t(unsigned int, nr, 256), i, j, written = 0;

        for (i = 0; i < count; i++) {
            out[i*2] = out[i*2+1] = 0;
            for (j = 0; j < 4; j++) {
                out[i*2] |= ((nib[i] >> (7-j)) & 1) << (j*2+1);
                out[i*2+1] |= ((nib[i] >> (3-j)) & 1) << (j*2+1);
            }
        }
        while (written < count * 2) {
            unsigned int segment = min_t(unsigned int, count * 2 - written,
                256 - (off & 255));
            uint32_t file_off = im->hfe.trk_off * 512 + (off & ~255) * 2
                + (im->cur_track & 1) * 256 + (off & 255);
            F_lseek(&im->fp, file_off);
            F_write(&im->fp, out + written, segment, NULL);
            off += segment;
            written += segment;
        }
        nib += count;
        nr -= count;
    }
}

static unsigned int hfe_put_nibbles(struct image *im, const uint8_t *nib,
    unsigned int nr, uint32_t pos)
{
    unsigned int cur = im->hfe.write_sector, i = 0, count = 0;

    if (cur >= 16)
        cur = hfe_data_sector(im, pos);
    while (i + 3 <= nr) {
        uint32_t off;
        unsigned int len;
        if ((nib[i] != 0xd5) || (nib[i+1] != 0xaa)) {
            i++;
            continue;
        }
        if ((nib[i+2] == 0x96) && (i + 11 <= nr)) {
            cur = ((nib[i+7] << 1) | 1) & nib[i+8] & 15;
            off = im->hfe.addr_off[cur];
            len = hfe_field_len(nib + i, nr - i, 11);
        } else if ((nib[i+2] == 0xad) && (i + 346 <= nr)) {
            if (cur >= 16) {
                i++;
                continue;
            }
            off = im->hfe.data_off[cur];
            len = hfe_field_len(nib + i, nr - i, 346);
        } else {
            i++;
            continue;
        }
        if (off == HFE_NO_FIELD) {
            i++;
            continue;
        }
        hfe_put_field(im, off, nib + i, len);
        im->hfe.write_sector = (nib[i+2] == 0x96) ? cur : HFE_NO_FIELD;
        count++;
        i += len;
    }
    return count;
}

static bool_t hfe_apple2_write_track(struct image *im, bool_t *handled)
{
    struct write *write = get_write(im, im->wr_cons);
    struct image_buf *wr = &im->bufs.write_bc;
    uint8_t *buf = wr->p;
    uint8_t *nib = (uint8_t *)im->bufs.write_data.p + HFE_NIB_OFF;
    unsigned int bufmask = wr->len - 1, count;
    uint32_t c = wr->cons, p = wr->prod & ~31;
    uint8_t acc = im->hfe.a2_write.acc, nbits = im->hfe.a2_write.nbits;
    bool_t flush;

    *handled = TRUE;
    barrier();
    flush = (im->wr_cons != im->wr_bc);
    if (flush)
        p = write->bc_end;

    for (; c < p; c += 2) {
        unsigned int first, second, bit;
        if (c + 1 >= p)
            break;
        first = (buf[(c/8) & bufmask] >> (7 - (c&7))) & 1;
        second = (buf[((c+1)/8) & bufmask] >> (7 - ((c+1)&7))) & 1;
        bit = first | second;
        if (!nbits && !bit)
            continue;
        acc = (acc << 1) | bit;
        if (++nbits < 8)
            continue;
        if (im->hfe.a2_write.nr < HFE_NIB_MAX)
            nib[im->hfe.a2_write.nr++] = acc;
        else
            im->hfe.a2_write.lost = TRUE;
        acc = nbits = 0;
    }
    im->hfe.a2_write.acc = acc;
    im->hfe.a2_write.nbits = nbits;
    wr->cons = c;

    if (!flush)
        return FALSE;

    count = im->hfe.a2_write.lost ? 0
        : hfe_put_nibbles(im, nib, im->hfe.a2_write.nr, im->hfe.a2_write.start);
    if (!count) {
        im->hfe.write_sector = HFE_NO_FIELD;
        wr->cons = im->hfe.a2_write.bc_start;
        *handled = FALSE;
        return FALSE;
    }
    return TRUE;
}
#endif

static bool_t hfe_raw_write_track(struct image *im)
{
    const unsigned int batch_secs = 8;
    bool_t flush;
    struct write *write = get_write(im, im->wr_cons);
    struct image_buf *wr = &im->bufs.write_bc;
    uint8_t *buf = wr->p;
    uint8_t b;
    unsigned int bufmask = wr->len - 1;
    uint8_t *w, *wrbuf = im->bufs.write_data.p;
    uint32_t i, space, c = wr->cons / 8, p = wr->prod / 8;
    bool_t is_v3 = im->hfe.is_v3;
    bool_t writeback = FALSE;
#if TARGET != TARGET_apple2
    const bool_t log_write = !apple2_mode;
    time_t t;
#endif

    /* If we are processing final data then use the end index. An Apple2 write
     * can end in mid-byte: leave the trailing byte in the image untouched. */
    barrier();
    flush = (im->wr_cons != im->wr_bc);
    if (flush) {
#if TARGET_SUPPORTS_APPLE2
        if (apple2_mode)
            p = write->bc_end / 8;
        else
#endif
            p = (write->bc_end + 4) / 8;
    }

    if (im->hfe.write_batch.len == 0) {
        ASSERT(!im->hfe.write_batch.dirty);
        im->hfe.write_batch.off = (im->hfe.trk_pos & ~255) << 1;
        im->hfe.write_batch.len = min_t(
            uint32_t, batch_secs * 512,
            (((im->hfe.trk_len * 2) + 511) & ~511) - im->hfe.write_batch.off);
        F_lseek(&im->fp, im->hfe.trk_off * 512 + im->hfe.write_batch.off);
        F_read(&im->fp, wrbuf, im->hfe.write_batch.len, NULL);
        F_lseek(&im->fp, im->hfe.trk_off * 512 + im->hfe.write_batch.off);
    }

    for (;;) {

        uint32_t batch_off, off = im->hfe.trk_pos;
        UINT nr;

        /* All bytes remaining in the raw-bitcell buffer. */
        nr = space = (p - c) & bufmask;
        /* Limit to end of current 256-byte HFE block. */
        nr = min_t(UINT, nr, 256 - (off & 255));
        /* Limit to end of HFE track. */
        nr = min_t(UINT, nr, im->hfe.trk_len - off);

        /* Bail if no bytes to write. */
        if (nr == 0)
            break;

        /* Bail if required data not in the write buffer. */
        batch_off = (off & ~255) << 1; 
        if ((batch_off < im->hfe.write_batch.off)
            || (batch_off >= (im->hfe.write_batch.off
                              + im->hfe.write_batch.len))) {
            writeback = TRUE;
            break;
        }

        /* Encode into the sector buffer for later write-out. */
        w = wrbuf
            + (im->cur_track & 1) * 256
            + batch_off - im->hfe.write_batch.off
            + (off & 255);

        i = 0;

        if (is_v3 && off == im->hfe.write.start && off != 0) {
            /* Avoid starting write in the middle of an opcode. */
            if (w[-2] == OP_SkipBits) {
                i++;
            } else {
                switch (w[-1]) {
                case OP_SkipBits:
                    i += 2;
                    break;
                case OP_Bitrate:
                    i++;
                    break;
                default:
                    break;
                }
            }
        }

        if (!is_v3) {
            while (i < nr)
                w[i++] = _rbit32(buf[c++ & bufmask]) >> 24;
        } else {
            while (i < nr) {
                if ((w[i] & 0xf) == 0xf) {
                    switch (w[i]) {
                    case OP_SkipBits:
                        /* Keep the write byte-aligned. This changes the length
                         * of the track by 8+skip bitcells, but overwriting
                         * OP_SkipBits should be rare. */
                        w[i++] = OP_Nop;
                        continue;

                    case OP_Bitrate:
                        /* Assume bitrate does not change significantly for the
                         * entire track, and write_bc_ticks already adjusted
                         * when reading. */
                        i += 2;
                        continue;

                    case OP_Nop:
                    case OP_Index:
                    default:
                        /* Preserve opcode. But making sure not to write past
                         * end of buffer. */
                        i++;
                        continue;

                    case OP_Rand:
                        /* Replace with data. */
                        break;
                    }
                }
                b = _rbit32(buf[c++ & bufmask]) >> 24;
                /* HFEv3 can't handle a run of 1s as it will appear like an
                 * opcode. If we encounter such a run, then either it is
                 * garbage or the file needs twice the bitrate. Assume garbage;
                 * a bad bitrate would fail rapidly. */
                if ((b & 0xf) == 0xf)
                    b ^= 2;
                w[i++] = b;
            }
        }
        im->hfe.write_batch.dirty = TRUE;

        im->hfe.trk_pos += i; /* i may be larger than nr due to opcodes. */
        if (im->hfe.trk_pos >= im->hfe.trk_len) {
            ASSERT(im->hfe.trk_pos == im->hfe.trk_len);
            im->hfe.trk_pos = 0;
            im->hfe.write.wrapped = TRUE;
        }
    }

    if (writeback) {
        /* If writeback requested then ensure we get called again. */
        flush = FALSE;
    } else if (flush) {
        /* If this is the final call, we should do writeback. */
        writeback = TRUE;
    }

    if (writeback && im->hfe.write_batch.dirty) {
#if TARGET != TARGET_apple2
        if (log_write) {
            t = time_now();
            printk("Write %u-%u (%u)... ",
                   im->hfe.write_batch.off,
                   im->hfe.write_batch.off + im->hfe.write_batch.len - 1,
                   im->hfe.write_batch.len);
        }
#endif
        F_write(&im->fp, wrbuf, im->hfe.write_batch.len, NULL);
#if TARGET != TARGET_apple2
        if (log_write)
            printk("%u us\n", time_diff(t, time_now()) / TIME_MHZ);
#endif
        im->hfe.write_batch.len = 0;
        im->hfe.write_batch.dirty = FALSE;
    }

#if TARGET != TARGET_apple2
    if (log_write && flush && im->hfe.write.wrapped
        && (im->hfe.trk_pos > im->hfe.write.start))
        printk("Wrapped (%u > %u)\n", im->hfe.trk_pos, im->hfe.write.start);
#endif

    wr->cons = c * 8;

    return flush;
}

static bool_t hfe_write_track(struct image *im)
{
#if TARGET_SUPPORTS_APPLE2
    if (apple2_mode && im->hfe.field_map_valid) {
        bool_t handled;
        bool_t completed = hfe_apple2_write_track(im, &handled);
        if (handled)
            return completed;
    }
#endif
    return hfe_raw_write_track(im);
}

static const struct image_handler hfe_image_handler = {
    .setup_track = hfe_setup_track,
    .read_track = hfe_read_track,
    .rdata_flux = hfe_rdata_flux,
    .write_track = hfe_write_track,
};

/*
 * Local variables:
 * mode: C
 * c-file-style: "Linux"
 * c-basic-offset: 4
 * tab-width: 4
 * indent-tabs-mode: nil
 * End:
 */

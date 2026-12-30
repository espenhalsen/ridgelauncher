/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* What the program reads of the picture stream itself (phone.h says why so little). Written from
 * the published standard for this kind of stream; no system call, and nothing is kept between
 * calls. Every read is held inside what was handed over: a stream comes from the phone, through
 * another program's memory, and may hold anything. */
#include "phone.h"

/* ---- bits ---- */

typedef struct {
    const u8 *data;
    u32 length, at; /* the bytes, and the next one */
    u32 noughts;    /* how many bytes of nought lie right before it */
    u32 have;       /* bits not yet taken of `byte` */
    u8 byte;
    int past;       /* a read went past the end: every number read since is nought and means nothing */
} Bits;

static u32 bit(Bits *b)
{
    if (!b->have) {
        /* After two bytes of nought a 3 is no part of the numbers: it was put there so that
         * nothing inside a unit looks like the start of one. */
        if (b->at < b->length && b->noughts >= 2 && b->data[b->at] == 3) {
            b->at++;
            b->noughts = 0;
        }
        if (b->at >= b->length) {
            b->past = 1;
            return 0;
        }
        b->byte = b->data[b->at++];
        b->noughts = b->byte ? 0 : b->noughts + 1;
        b->have = 8;
    }
    b->have--;
    return (b->byte >> b->have) & 1u;
}

static u32 bits(Bits *b, u32 count)
{
    u32 value = 0;
    while (count--) value = value << 1 | bit(b);
    return value;
}

/* A number in the stream's own code: so many noughts, a one, and as many bits again. */
static u32 number(Bits *b)
{
    u32 noughts = 0;
    while (!bit(b)) {
        if (b->past || ++noughts > 31) {
            b->past = 1;
            return 0;
        }
    }
    return noughts ? (1u << noughts) - 1 + bits(b, noughts) : 0;
}

/* The same code for a number with a sign: 1, -1, 2, -2 and so on. */
static i32 signed_number(Bits *b)
{
    u32 k = number(b);
    return (k & 1) ? (i32)((k + 1) >> 1) : -(i32)(k >> 1);
}

/* A list of scaling numbers, which this program has no use for: read so as to come past it. */
static void scaling_list(Bits *b, u32 size)
{
    i32 last = 8, next = 8;
    u32 i;
    for (i = 0; i < size; i++) {
        if (next) next = (last + signed_number(b) + 256) & 255;
        if (next) last = next;
    }
}

static int has_more_before_the_size(u32 profile)
{
    static const u8 such[] = {100, 110, 122, 244, 44, 83, 86, 118, 128, 138, 139, 134, 135};
    i32 i;
    for (i = 0; i < countof(such); i++)
        if (profile == such[i]) return 1;
    return 0;
}

int h264_size(const u8 *unit, u32 length, H264Size *out)
{
    Bits b;
    u32 chroma = 1, own_planes = 0, order, i, blocks_wide, units_high, crop[4] = {0, 0, 0, 0};
    u32 step_x, step_y, cut_x, cut_y;
    int frames_only;

    memset(out, 0, sizeof *out);
    if (!unit || length < 5 || (unit[0] & 0x80) || (unit[0] & 0x1F) != H264_SET) return 0;
    memset(&b, 0, sizeof b);
    b.data = unit + 1;
    b.length = length - 1;

    out->profile = bits(&b, 8);
    bits(&b, 8); /* what the stream promises to keep to */
    out->level = bits(&b, 8);
    number(&b); /* which set this is */
    if (has_more_before_the_size(out->profile)) {
        chroma = number(&b);
        if (chroma > 3) return 0;
        if (chroma == 3) own_planes = bit(&b);
        number(&b); /* the depth of the brightness */
        number(&b); /* and of the colours */
        bit(&b);
        if (bit(&b)) {
            u32 lists = chroma != 3 ? 8 : 12;
            for (i = 0; i < lists && !b.past; i++)
                if (bit(&b)) scaling_list(&b, i < 6 ? 16 : 64);
        }
    }
    number(&b); /* how many bits a picture's number has */
    order = number(&b);
    if (order == 0) {
        number(&b);
    } else if (order == 1) {
        u32 count;
        bit(&b);
        signed_number(&b);
        signed_number(&b);
        count = number(&b);
        if (count > 255) return 0;
        for (i = 0; i < count && !b.past; i++) signed_number(&b);
    } else if (order != 2) {
        return 0;
    }
    out->references = number(&b);
    bit(&b);
    blocks_wide = number(&b);
    units_high = number(&b);
    frames_only = (int)bit(&b);
    if (!frames_only) bit(&b);
    bit(&b);
    if (bit(&b))
        for (i = 0; i < 4; i++) crop[i] = number(&b); /* left, right, top, bottom */
    if (b.past) return 0;

    if (blocks_wide >= 256 || units_high >= 256) return 0;
    out->frames_only = frames_only;
    out->coded_width = 16 * (blocks_wide + 1);
    out->coded_height = 16 * (units_high + 1) * (frames_only ? 1u : 2u);
    /* The crop is counted in steps that follow from how the colours are kept. */
    if (own_planes || !chroma) {
        step_x = 1;
        step_y = frames_only ? 1 : 2;
    } else {
        step_x = chroma == 3 ? 1 : 2;
        step_y = (chroma == 1 ? 2u : 1u) * (frames_only ? 1u : 2u);
    }
    for (i = 0; i < 4; i++)
        if (crop[i] > H264_SIDE_MOST) return 0;
    cut_x = step_x * (crop[0] + crop[1]);
    cut_y = step_y * (crop[2] + crop[3]);
    if (cut_x >= out->coded_width || cut_y >= out->coded_height) return 0;
    out->width = out->coded_width - cut_x;
    out->height = out->coded_height - cut_y;
    out->left = step_x * crop[0];
    out->top = step_y * crop[2];
    return out->width <= H264_SIDE_MOST && out->height <= H264_SIDE_MOST;
}

/* ---- the units of a record ---- */

static void unit_seen(H264Seen *seen, const u8 *data, u32 at, u32 length, u32 begins)
{
    u32 kind;
    while (length && !data[at + length - 1]) length--; /* noughts at its end are no part of a unit */
    seen->units++;
    if (!length || (data[at] & 0x80)) {
        seen->bad++;
        return;
    }
    kind = data[at] & 0x1F;
    seen->kinds |= 1u << kind;
    if (kind == H264_SET && !seen->set_length) {
        seen->set_at = at;
        seen->set_length = length;
    }
    if (kind == H264_PICTURE_SET && !seen->picture_set_length) {
        seen->picture_set_at = at;
        seen->picture_set_length = length;
    }
    if (kind >= 1 && kind <= 5 && seen->picture_at > begins) seen->picture_at = begins;
}

static u32 length_at(const u8 *p)
{
    return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3];
}

/* Where a start code begins at or after `from`: two noughts and a one, with one more nought in
 * front when there is one. `*behind` is the first byte after it. The length when there is none. */
static u32 start_code(const u8 *data, u32 length, u32 from, u32 *behind)
{
    u32 i;
    for (i = from; i + 3 <= length; i++) {
        if (data[i] || data[i + 1] || data[i + 2] != 1) continue;
        *behind = i + 3;
        return i > from && !data[i - 1] ? i - 1 : i;
    }
    *behind = length;
    return length;
}

int h264_units(u8 *data, u32 length, H264Seen *seen)
{
    u32 at, n = 0, behind, next, next_behind;

    memset(seen, 0, sizeof *seen);
    seen->picture_at = length;
    if (!data || length < 5) return 0;

    /* As lengths: each more than nought and inside the data, the last unit ending where the data ends. */
    for (at = 0; at + 4 <= length; at += 4 + n) {
        n = length_at(data + at);
        if (!n || n > length - at - 4) break;
    }
    if (at == length) {
        for (at = 0; at < length; at += 4 + n) {
            n = length_at(data + at);
            unit_seen(seen, data, at + 4, n, at);
            data[at] = data[at + 1] = data[at + 2] = 0;
            data[at + 3] = 1;
        }
        seen->had_lengths = 1;
        return 1;
    }

    /* As start codes: the first at the very beginning. */
    if (start_code(data, length, 0, &behind) != 0) return 0;
    at = 0;
    while (behind < length) {
        next = start_code(data, length, behind, &next_behind);
        unit_seen(seen, data, behind, next - behind, at);
        at = next;
        behind = next_behind;
    }
    return seen->units > 0;
}

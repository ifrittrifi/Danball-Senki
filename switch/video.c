#include "video.h"
#include "psmf.h"
#include "sharpen.h"

#include <libavcodec/avcodec.h>
#include <stdlib.h>
#include <string.h>

#define AUDIO_TARGET 12000         /* cadangan suara, ~250 ms */

typedef struct {
    psmf vin, ain;                 /* dibaca terpisah: gambar dan suara tidak saling menunggu */
    FILE *vf, *af;
    AVCodecContext *video, *audio;
    AVCodecParserContext *parser;
    AVPacket *pkt;
    AVFrame *frame;
    uint8_t es[65536 + AV_INPUT_BUFFER_PADDING_SIZE];
    uint8_t au[8192 + AV_INPUT_BUFFER_PADDING_SIZE];
    uint32_t rgba[VIDEO_W * VIDEO_H];
    int audio_end;
    uint32_t *big;                 /* 2 gambar SHARP_W x SHARP_H bila ditajamkan */
    uint64_t sharpen_us;
} player;

static uint8_t clamp8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

/* YUV420 BT.601 rentang terbatas -> RGBA. */
static void convert(player *p, const AVFrame *f) {
    const int w = f->width < VIDEO_W ? f->width : VIDEO_W, h = f->height < VIDEO_H ? f->height : VIDEO_H;
    for (int y = 0; y < h; y++) {
        const uint8_t *ly = f->data[0] + y * f->linesize[0];
        const uint8_t *u = f->data[1] + (y / 2) * f->linesize[1], *v = f->data[2] + (y / 2) * f->linesize[2];
        uint32_t *out = p->rgba + y * VIDEO_W;
        for (int x = 0; x < w; x++) {
            const int c = 298 * (ly[x] - 16) + 128, d = u[x / 2] - 128, e = v[x / 2] - 128;
            out[x] = 0xFF000000u | (uint32_t)clamp8((c + 516 * d) >> 8) << 16 |
                     (uint32_t)clamp8((c - 100 * d - 208 * e) >> 8) << 8 | clamp8((c + 409 * e) >> 8);
        }
    }
}

/* Satu frame ATRAC3+ -> PCM 16-bit. Dekoder dibuka saat ukuran frame diketahui. */
static void decode_audio(player *p, int size, const video_io *io) {
    static int16_t pcm[4096 * 2];
    if (!p->audio) {
        const AVCodec *c = avcodec_find_decoder(AV_CODEC_ID_ATRAC3P);
        if (!c || !(p->audio = avcodec_alloc_context3(c))) return;
        p->audio->sample_rate = 44100;
        p->audio->block_align = size;
#if LIBAVCODEC_VERSION_MAJOR >= 60
        av_channel_layout_default(&p->audio->ch_layout, 2);
#else
        p->audio->channels = 2;
        p->audio->channel_layout = AV_CH_LAYOUT_STEREO;
#endif
        if (avcodec_open2(p->audio, c, NULL) < 0) { avcodec_free_context(&p->audio); return; }
    }
    p->pkt->data = p->au;
    p->pkt->size = size;
    if (avcodec_send_packet(p->audio, p->pkt) < 0) return;
    while (avcodec_receive_frame(p->audio, p->frame) >= 0) {
        const float *l = (const float *)p->frame->data[0];
        const float *r = p->frame->data[1] ? (const float *)p->frame->data[1] : l;
        const int n = p->frame->nb_samples < 4096 ? p->frame->nb_samples : 4096;
        for (int i = 0; i < n; i++) {
            const int a = (int)(l[i] * 32767.0f), b = (int)(r[i] * 32767.0f);
            pcm[i * 2] = (int16_t)(a < -32768 ? -32768 : a > 32767 ? 32767 : a);
            pcm[i * 2 + 1] = (int16_t)(b < -32768 ? -32768 : b > 32767 ? 32767 : b);
        }
        io->audio(pcm, n);
    }
}

static void feed_audio(player *p, const video_io *io) {
    while (!p->audio_end && io->audio_queued() < AUDIO_TARGET) {
        const int size = psmf_audio_frame(&p->ain, p->au, 8192);
        if (size > 0) {
            memset(p->au + size, 0, AV_INPUT_BUFFER_PADDING_SIZE);
            decode_audio(p, size, io);
            continue;
        }
        const uint8_t *d;
        int n, t;
        while ((t = psmf_next(&p->ain, &d, &n)) == PSMF_VIDEO) { }
        if (t == PSMF_END) p->audio_end = 1;
        else psmf_audio_push(&p->ain, d, n);
    }
}

typedef struct { uint64_t start, last; int decoded, shown, stop, skipped; unsigned gap_ms; } clockwork;

/* Tampilkan semua frame yang sudah keluar dari dekoder, masing-masing pada waktunya. */
static void show_frames(player *p, clockwork *c, const video_io *io) {
    while (!c->stop && avcodec_receive_frame(p->video, p->frame) >= 0) {
        const uint64_t due = c->start + (uint64_t)c->decoded++ * 1001000u / 30u;      /* 29,97 fps */
        feed_audio(p, io);
        if (io->stop()) { c->stop = 1; break; }
        const uint64_t now = io->usec();
        if (now > due + 100000 && (c->decoded & 3)) { c->skipped++; continue; }   /* tertinggal: lompati */
        if (now < due) io->sleep_usec(due - now);
        convert(p, p->frame);
        if (p->big) {
            uint32_t *out = p->big + SHARP_W * SHARP_H;
            const uint64_t t0 = io->usec();
            sharpen_2x(p->rgba, p->big, out);
            p->sharpen_us += io->usec() - t0;
            io->present(out, SHARP_W, SHARP_H);
        } else io->present(p->rgba, VIDEO_W, VIDEO_H);
        const uint64_t done = io->usec();
        if (c->last && (unsigned)((done - c->last) / 1000u) > c->gap_ms) c->gap_ms = (unsigned)((done - c->last) / 1000u);
        c->last = done;
        c->shown++;
    }
}

static void decode_video(player *p, const uint8_t *data, int len, clockwork *c, const video_io *io) {
    do {
        uint8_t *out;
        int size;
        const int used = av_parser_parse2(p->parser, p->video, &out, &size, data, len,
                                          AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
        if (used < 0) return;
        if (data) data += used;
        len -= used;
        if (size) {
            p->pkt->data = out;
            p->pkt->size = size;
            avcodec_send_packet(p->video, p->pkt);
            show_frames(p, c, io);
        } else if (!data) break;
    } while (len > 0 && !c->stop);
}

int video_play(const char *path, long long at, int sharpen, const video_io *io, video_stats *st) {
    int shown = -1;
    player *p = calloc(1, sizeof *p);
    if (!p) return -1;
    if (sharpen) p->big = malloc(2u * SHARP_W * SHARP_H * 4u);   /* gagal: tanpa penajaman */
    p->vf = fopen(path, "rb");
    p->af = fopen(path, "rb");
    const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_H264);
    if (p->vf && p->af && codec && !psmf_open(&p->vin, p->vf, at) && !psmf_open(&p->ain, p->af, at) &&
        (p->parser = av_parser_init(AV_CODEC_ID_H264)) && (p->video = avcodec_alloc_context3(codec)) &&
        avcodec_open2(p->video, codec, NULL) >= 0 && (p->pkt = av_packet_alloc()) && (p->frame = av_frame_alloc())) {
        clockwork c = { 0 };
        feed_audio(p, io);
        c.start = io->usec();
        const uint8_t *d;
        int n, t;
        while (!c.stop && (t = psmf_next(&p->vin, &d, &n)) != PSMF_END) {
            if (t != PSMF_VIDEO) continue;
            memcpy(p->es, d, (size_t)n);
            memset(p->es + n, 0, AV_INPUT_BUFFER_PADDING_SIZE);
            decode_video(p, p->es, n, &c, io);
            feed_audio(p, io);
            if (io->stop()) c.stop = 1;
        }
        if (!c.stop) {                             /* sisa di parser dan dekoder */
            decode_video(p, NULL, 0, &c, io);
            avcodec_send_packet(p->video, NULL);
            show_frames(p, &c, io);
        }
        /* Biarkan sisa suara habis. */
        for (int i = 0; !c.stop && i < 100 && (!p->audio_end || io->audio_queued() > 1024); i++) {
            feed_audio(p, io);
            io->sleep_usec(10000);
            c.stop = io->stop();
        }
        shown = c.shown;
        st->skipped = c.skipped;
        st->gap_ms = c.gap_ms;
        st->sharpen_us = c.shown ? (unsigned)(p->sharpen_us / (unsigned)c.shown) : 0;
    }
    if (p->parser) av_parser_close(p->parser);
    avcodec_free_context(&p->video);
    avcodec_free_context(&p->audio);
    av_packet_free(&p->pkt);
    av_frame_free(&p->frame);
    if (p->vf) fclose(p->vf);
    if (p->af) fclose(p->af);
    free(p->big);
    free(p);
    return shown;
}

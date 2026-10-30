/* Mana PPC: see indeo4_api.h. */

#include "ffcompat.h"
#include "indeo4_api.h"

extern AVCodec ff_indeo4_decoder;

#define PADDING 64

struct Indeo4 {
    AVCodecContext context;
    AVFrame *frame;
    uint8_t *packet;
    int packetSize;
};

Indeo4 *indeo4_open(void)
{
    Indeo4 *decoder = (Indeo4 *)calloc(1, sizeof(Indeo4));

    if (decoder == NULL)
        return NULL;
    decoder->context.codec_id = AV_CODEC_ID_INDEO4;
    decoder->context.max_pixels = INT_MAX;
    decoder->context.priv_data = calloc(1, (size_t)ff_indeo4_decoder.priv_data_size);
    decoder->frame = av_frame_alloc();
    if (decoder->context.priv_data == NULL || decoder->frame == NULL ||
        ff_indeo4_decoder.init(&decoder->context) < 0) {
        indeo4_close(decoder);
        return NULL;
    }
    return decoder;
}

int indeo4_decode(Indeo4 *decoder, const uint8_t *data, int size, int skipOutput, const uint8_t *planes[3],
                  int pitches[3], int *width, int *height)
{
    AVPacket packet;
    int got = 0, result, i;

    if (size + PADDING > decoder->packetSize) {
        free(decoder->packet);
        decoder->packetSize = size + PADDING;
        decoder->packet = (uint8_t *)malloc((size_t)decoder->packetSize);
        if (decoder->packet == NULL) {
            decoder->packetSize = 0;
            return AVERROR(ENOMEM);
        }
    }
    memcpy(decoder->packet, data, (size_t)size);
    memset(decoder->packet + size, 0, PADDING);
    packet.data = decoder->packet;
    packet.size = size;
    /* FFmpeg hands the decoder an empty frame each time; the port keeps
       the frame and its buffer (ff_get_buffer reuses it), which saves an
       allocation of the whole picture per frame. */
    decoder->context.skip_output = skipOutput;
    result = ff_indeo4_decoder.decode(&decoder->context, decoder->frame, &got, &packet);
    if (result < 0)
        return result;
    if (!got)
        return 0;
    if (skipOutput)
        return 1;
    /* A delayed frame decoded while its output was skipped has no picture. */
    if (decoder->frame->data[1] == NULL)
        return 0;
    for (i = 0; i < 3; ++i) {
        planes[i] = decoder->frame->data[i];
        pitches[i] = decoder->frame->linesize[i];
    }

    *width = decoder->context.width;
    *height = decoder->context.height;
    return 1;
}

void indeo4_set_row_output(Indeo4 *decoder, Indeo4RowProc rows, void *user)
{
    decoder->context.row_sink = rows;
    decoder->context.row_sink_user = user;
}

void indeo4_close(Indeo4 *decoder)
{
    if (decoder == NULL)
        return;
    if (decoder->context.priv_data)
        ff_indeo4_decoder.close(&decoder->context);
    free(decoder->context.priv_data);
    av_frame_free(&decoder->frame);
    free(decoder->packet);
    free(decoder);
}

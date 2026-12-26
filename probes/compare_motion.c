/* Compare every defined US combat channel with the offline reference.
 * Copyright 2026 Andrei Kiralv. See docs/native-fighter.md and NOTICE. */
#include "viewer/disc.h"
#include <stdio.h>
#include <stdlib.h>

static int check(const viewer_disc *disc, FILE *reference) {
    unsigned banks = 0, clips = 0, frames = 0, total = 0;
    for (unsigned record = 293; record <= 330; ++record) {
        ehr_motion_bank bank;
        if (!ehr_motion_open(&disc->assets, record, &bank)) continue;
        ++banks;
        for (unsigned i = 0; i < bank.count; ++i) {
            ehr_clip clip;
            int ticks = fgetc(reference), channels = fgetc(reference);
            if (!ehr_motion_decode(&disc->tables, &bank, i, &clip) ||
                ticks != (int)clip.ticks || channels < 1 || channels > EHR_CHANNELS) {
                fprintf(stderr, "Unexpected clip in record %u, index %u\n", record, i);
                return 0;
            }
            ++clips;
            for (unsigned t = 0; t < clip.ticks; ++t) {
                int16_t expected[EHR_CHANNELS];
                ehr_sample sample;
                if (!ehr_motion_sample(&clip, t, &sample) ||
                    fread(expected, sizeof *expected, channels, reference) != (size_t)channels) return 0;
                for (int n = 0; n < channels; ++n) {
                    if (sample.channel[n] != expected[n]) {
                        fprintf(stderr, "Record %u clip %u tick %u channel %d expected %d, got %d\n",
                                record, i, t, n, expected[n], sample.channel[n]);
                        return 0;
                    }
                }
                ++frames;
                total += (unsigned)channels;
            }
        }
    }
    if (fgetc(reference) != EOF || !feof(reference) || banks != 33 || clips != 3797 ||
        frames != 287031 || total != 20498471) return 0;
    printf("%u banks, %u clips, %u ticks, %u matching channel values\n", banks, clips, frames, total);
    return 1;
}

int viewer_command(int argc, char **argv) {
    if (argc != 2) return 2;
    FILE *samples = fopen("samples.bin", "rb");
    if (!samples) return 1;
    viewer_disc *disc = viewer_open_image(argv[1]);
    int ok = disc && check(disc, samples);
    free(disc);
    fclose(samples);
    return ok ? 0 : 1;
}

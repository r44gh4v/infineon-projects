/* The kit's own speaker: TLV320DAC3100 (DAC + class-D amplifier) fed by the CM55 synth. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

void speaker_boot(void);                 /* before the CM55 starts: clear the mailbox, set the audio clock */
bool speaker_init(void);                 /* after sensors_init(): set up the DAC over I2C */
void speaker_send(const char *json);
void speaker_sample(const uint8_t *ulaw, uint32_t n);
void speaker_on(bool on);
void speaker_volume(int percent);
void speaker_tick(void);                 /* powers the amplifier down once the sound has faded */
int  speaker_status(char *out, int n);   /* JSON for the "spk" command */

typedef struct { bool ok, on; int volume; } speaker_t;
extern speaker_t speaker;

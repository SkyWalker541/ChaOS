/* ChaOS: USB sound devices' descriptors, for tools/usbrole-check.c. Made up,
 * not read from real ones: earpods is wired so that the kernel names its
 * controls as players have reported Apple's (05ac:110b): "Headset Playback
 * Volume" twice, a mono one of the microphone's first, then the music's. */
#define DEV(uac) 18,1, 0,2, uac?0xef:0,uac?2:0,uac?1:0, 64, 0x09,0x12, 1,0, 0,1, 0,0,0, 1
#define CFG(len) CFGN(len, 1)
#define CFGN(len, num) 9,2, (len)&255,(len)>>8, 1,num,0,0x80,50
#define AC1 9,4, 0,0,0, 1,1,0, 0
#define HDR(total) 9,0x24,1, 0,1, (total)&255,(total)>>8, 1, 1
/* the music's own interface: off, and 48 kHz stereo into terminal 1 */
#define AS 9,4, 1,0,0, 1,2,0, 0,  9,4, 1,1,1, 1,2,0, 0, \
	7,0x24,1, 1,1,1,0,  11,0x24,2, 1,2,2,16,1,0x80,0xbb,0, \
	9,5, 1,9, 0xc8,0, 4,0,0,  7,0x25,1, 0,0,0,0
#define IT(id,lo,hi,ch) 12,0x24,2, id, lo,hi, 0, ch, (ch)==2?3:0,0, 0,0
#define OT(id,lo,hi,src) 9,0x24,3, id, lo,hi, 0, src, 0
/* mute on the master, volume on each of two channels; or both on the master */
#define FU_ST(id,src) 10,0x24,6, id,src, 1, 1,2,2, 0
#define FU_MONO(id,src) 9,0x24,6, id,src, 1, 3,0, 0
/* mute and volume on the master, and volume on both channels too */
#define FU_BOTH(id,src) 10,0x24,6, id,src, 1, 3,2,2, 0
#define MIX(id,a,b) 13,0x24,4, id, 2,a,b, 2,3,0, 0, 0, 0

#define UNITS(...) sizeof((unsigned char[]){ __VA_ARGS__ })

/* the microphone (2, a headset's) by its own volume (4), mixed (6) with the
 * music (1), and a volume for both (5) into the headset (7); the microphone to
 * the bus (9). The kernel names 4 by what feeds it and 5 by where it goes,
 * "Headset" both times, 4 first. */
#define U_EAR IT(1,1,1,2), IT(2,2,4,1), FU_MONO(4,2), MIX(6,4,1), FU_ST(5,6), \
	OT(7,2,4,5), FU_MONO(8,2), OT(9,1,1,8)
static const unsigned char earpods[] = { DEV(0), CFG(9+9+9+UNITS(U_EAR)+61), AC1, HDR(9+UNITS(U_EAR)), U_EAR, AS };

/* a DAC with no microphone, whose one unit has a master and two channels:
 * two controls of one name, both the music's */
#define U_DAC IT(1,1,1,2), FU_BOTH(5,1), OT(7,2,3,5)
static const unsigned char dac[] = { DEV(0), CFG(9+9+9+UNITS(U_DAC)+61), AC1, HDR(9+UNITS(U_DAC)), U_DAC, AS };

/* a microphone called one ("Mic"), then a volume for the two mixed */
#define U_MIC IT(1,1,1,2), IT(2,1,2,1), FU_MONO(4,2), MIX(6,4,1), FU_ST(5,6), OT(7,2,3,5)
static const unsigned char mic[] = { DEV(0), CFG(9+9+9+UNITS(U_MIC)+61), AC1, HDR(9+UNITS(U_MIC)), U_MIC, AS };

/* a line in played through: not a microphone, as before */
#define U_LINE IT(1,1,1,2), IT(2,3,6,2), FU_ST(4,2), FU_ST(5,1), MIX(6,4,5), OT(7,1,3,6)
static const unsigned char line_in[] = { DEV(0), CFG(9+9+9+UNITS(U_LINE)+61), AC1, HDR(9+UNITS(U_LINE)), U_LINE, AS };

/* Two configurations, the second in use: unit 5 is the microphone's in the
 * first and the music's in the second */
#define U_MIC5 IT(1,1,1,2), IT(2,2,4,1), FU_MONO(5,2), MIX(6,5,1), OT(7,2,4,6)
static const unsigned char two_configs[] = { DEV(0),
	CFGN(9+9+9+UNITS(U_MIC5)+61, 1), AC1, HDR(9+UNITS(U_MIC5)), U_MIC5, AS,
	CFGN(9+9+9+UNITS(U_DAC)+61, 2), AC1, HDR(9+UNITS(U_DAC)), U_DAC, AS };

/* Two audio control interfaces in one: the first's 5 is a microphone's, the
 * second's the music's */
static const unsigned char two_controls[] = { DEV(0),
	CFG(9+2*(9+9)+UNITS(U_MIC5)+UNITS(U_DAC)+61), AC1, HDR(9+UNITS(U_MIC5)), U_MIC5,
	9,4, 2,0,0, 1,1,0, 0, HDR(9+UNITS(U_DAC)), U_DAC, AS };

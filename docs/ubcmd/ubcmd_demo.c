/* Read ZaxNet UBCMD blocks out of SMPTE timecode user bits.

   The block codec below is the Nova firmware
   (Source/ZaxNet.cpp, Source/ZaxLanCmdStrings.cpp) and the same
   codec in the ERX (E:\Repos\mic\erx\source\ZaxNet.c).
   Zaxcom Inc. Copied here so a reader can be built without those trees.

   One LTC frame is one 32-bit user-bit word, printed the way both
   firmwares print it: eight hex digits, binary group 8 on the left
   (UserBits[3] .. UserBits[0]). Feed one word per line.

   Build:
     gcc -Wall -Wextra -std=c99 -o ubcmd_demo ubcmd_demo.c
     cl /W3 /D_CRT_SECURE_NO_WARNINGS ubcmd_demo.c

   ubcmd_demo --selftest          encode and decode sample commands
   ubcmd_demo sample.txt          decode a log of user-bit words
   ubcmd_demo                     decode words from stdin
*/

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int16_t  int16;
typedef int32_t  int32;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint8_t  uchar;

#define MAX_UBCMDFRAME16 16
#define MAXUBCMDVALUE    (MAX_UBCMDFRAME16 - 1)

#define UBCMD_SCENE      1
#define UBCMD_TAKE       2
#define UBCMD_GAIN       (0x80 + 1)
#define UBCMD_CHANNEL    (0x80 + 2)
#define UBCMD_TRANSPORT  (0x80 + 5)

struct UBCMDSTRUCT {
    uchar cmd, group, unit, wordcount;
    uchar tag;
    int32 Words32[16 + 1];
};

/* Nova leaves transmit on. The ERX turns receive on for an IFB model
   and transmit on for ERX1 / ERXTCD. The demo runs both so it can
   build a block and read it back. */
short gZaxnetAllowTCTX = 1;
short gZaxnetAllowTCRX = 1;

static const char *UBCMDstringLUT_0_5[] = {
    "zero",
    "SCENE",
    "TAKE",
    "REEL",
    "SEGNUM",
    "SET_ERX_DLY",
};

static const char *UBCMDstringLUT_0x80[] = {
    "0x80",
    "GAIN",
    "CHANNEL",
    "RAMPARMS16",
    "unuRamParms32",
    "TRANSPORT",
    "CHASE",
    "IFBMIX",
    "POWERROLL",
    "GAIN_INCDEC",
    "ERASE_ROM",
    "PROGRAM2",
    "PROGRAM6",
    "END_PROG",
    "NEW_SECTOR",
    "PROG_FILL32",
    "unuSTBY_TC",
    "SET_IFB_MODE",
    "SET_IFB_FREQ",
    "SET_TXPWR",
    "SET_TC",
    "unuSET_UB",
    "SET_TC_RATE",
    "SET_TC_JMODE",
    "SET_REMOTE_PWR",
    "SET_IDCODE",
    "SET_DBGMODE",
    "G_IDECold",
    "SET_LOWPOWER",
    "unu_SET_EDLY",
    "UNU1_NOPT",
    "SET_TXNAME",
    "TRX_CFG",
    "URX_CFG",
    "SYS_CFG_A",
    "SYS_CFG_B",
    "URX_PRESET",
    "CL_FREQ_CHANGING",
    "UNU_A6",
    "UNU_A7",
    "UNU_A8",
    "UNU_A9",
    "UNU_AA",
    "UNU_AB",
    "UNU_AC",
    "UNU_AD",
    "UNU_AE",
    "UNU_AF",
    "SETFWD_IDCODE",
    "SET_LOC_GRP",
    "SET_VHFchKHZ",
    "SET_VHFMODE",
    "SET_VHFtxPWR",
};

static char UBCMDstrTmp[20];

const char *GetUBCMDstring(unsigned cmd)
{
    if (cmd < sizeof UBCMDstringLUT_0_5 / sizeof UBCMDstringLUT_0_5[0])
        return UBCMDstringLUT_0_5[cmd];

    {
        unsigned c2 = cmd - 0x80;
        if (c2 < sizeof UBCMDstringLUT_0x80 / sizeof UBCMDstringLUT_0x80[0])
            return UBCMDstringLUT_0x80[c2];
    }

    sprintf(UBCMDstrTmp, "UCMD_0x%02X", cmd);
    return UBCMDstrTmp;
}

/* ---- codec, copied from Source/ZaxNet.cpp (ERX ZaxNet.c matches) ---- */

int RXCalcCmdBlockCheckSum(int32 *buf32)
{
    uint16 i, sum = 0, wordcount;

    wordcount = (uint16)(buf32[0] & 0xFF);

    for (i = 0; i < wordcount; i++) {
        sum = (uint16)(sum + ((buf32[i] >> 24) & 0xff));
        sum = (uint16)(sum + ((buf32[i] >> 16) & 0xff));
        sum = (uint16)(sum + ((buf32[i] >>  8) & 0xff));
        sum = (uint16)(sum + ((buf32[i] >>  0) & 0xff));
    }

    return sum & 0xff;
}

int InsertCmdBlockCheckSum(struct UBCMDSTRUCT *UBcmd)
{
    int32 sum;

    sum = RXCalcCmdBlockCheckSum(UBcmd->Words32);
    sum = 0xff & (0 - sum);
    UBcmd->Words32[1] &= 0xFF00FFFF;
    UBcmd->Words32[1] |= sum << 16;
    return (int)sum;
}

void CreateRawUBcmdData(struct UBCMDSTRUCT *UBcmd)
{
    if (UBcmd->wordcount > MAXUBCMDVALUE)
        UBcmd->wordcount = MAXUBCMDVALUE;

    UBcmd->Words32[0] = 0xFFFF0000 | (((UBcmd->tag) & 0xff) << 8) | ((UBcmd->wordcount & 0xff) << 0);
    UBcmd->Words32[1] = ((UBcmd->cmd & 0xff) << 24) | ((UBcmd->group & 0xff) << 8) | ((UBcmd->unit & 0xff) << 0);
    InsertCmdBlockCheckSum(UBcmd);
}

/* Nova's string packer. The extra wordcount++ is the null-terminator
   pad Nova adds for the TRX/IFB. The ERX copy of this function does
   not add that pad; the ERX timecode output does not use this function
   for scene and take (see PackErxSlate below). */
void InsertUBcmdString(struct UBCMDSTRUCT *UBcmd, char *str)
{
    int16 i = 0, wordindex = 2;

    UBcmd->Words32[wordindex + 1] = 0;
    UBcmd->Words32[wordindex + 2] = 0;
    UBcmd->Words32[wordindex + 3] = 0;
    UBcmd->Words32[wordindex + 4] = 0;

    for (;;) {
        UBcmd->Words32[wordindex] = 0;
        UBcmd->Words32[wordindex] |= (int32)((uint32)(unsigned char)str[i] << 24); if (str[i] == 0) break; i++;
        UBcmd->Words32[wordindex] |= (int32)((uint32)(unsigned char)str[i] << 16); if (str[i] == 0) break; i++;
        UBcmd->Words32[wordindex] |= (int32)((uint32)(unsigned char)str[i] <<  8); if (str[i] == 0) break; i++;
        UBcmd->Words32[wordindex] |= (int32)((uint32)(unsigned char)str[i] <<  0); if (str[i] == 0) break; i++;
        if (str[i] == 0) break;
        wordindex++;
        if (wordindex >= MAXUBCMDVALUE)
            break;
    }
    UBcmd->wordcount = (uchar)(wordindex + 1);
    UBcmd->wordcount++;
}

void BuildStringUBcmd(struct UBCMDSTRUCT *UBcmd, char *str)
{
    InsertUBcmdString(UBcmd, str);
    CreateRawUBcmdData(UBcmd);
}

int DecomposeUBcmdBlock(struct UBCMDSTRUCT *UBcmd)
{
    int16 sum;
    sum = (int16)RXCalcCmdBlockCheckSum(UBcmd->Words32);
    UBcmd->wordcount = (uchar)((UBcmd->Words32[0] >> 0) & 0xFF);
    UBcmd->tag       = (uchar)((UBcmd->Words32[0] >> 8) & 0xff);
    UBcmd->cmd       = (uchar)((UBcmd->Words32[1] >> 24) & 0xff);
    UBcmd->group     = (uchar)((UBcmd->Words32[1] >> 8) & 0xff);
    UBcmd->unit      = (uchar)((UBcmd->Words32[1] >> 0) & 0xff);
    return sum & 0xff;
}

void ExtractStringFromUBcmdBlock(char *str, struct UBCMDSTRUCT *UBcmd)
{
    int i, windex;

    DecomposeUBcmdBlock(UBcmd);

    if (UBcmd->wordcount > MAXUBCMDVALUE)
        UBcmd->wordcount = MAXUBCMDVALUE;

    i = 0;
    str[0] = 0;
    for (windex = 2; windex < UBcmd->wordcount; windex++) {
        str[i++] = (char)((UBcmd->Words32[windex] >> 24) & 0xff);
        str[i++] = (char)((UBcmd->Words32[windex] >> 16) & 0xff);
        str[i++] = (char)((UBcmd->Words32[windex] >>  8) & 0xff);
        str[i++] = (char)((UBcmd->Words32[windex] >>  0) & 0xff);
    }
    str[i] = 0;
}

void TC_Init_ZaxNet(int16 *UBcmdIndex, int16 *UBcmdIndexMax, int32 *UBcmdBlock)
{
    int i;
    *UBcmdIndex    = -1;
    *UBcmdIndexMax = -2;
    for (i = 0; i < MAX_UBCMDFRAME16; i++)
        UBcmdBlock[i] = 0;
}

int TC_GetUBcmdBlock(struct UBCMDSTRUCT *UBcmd, int16 *UBcmdIndex, int16 *UBcmdIndexMax, int32 *UBcmdBlock)
{
    int i, size;
    if (gZaxnetAllowTCRX == 0) return 0;

    size = (UBcmdBlock[0] & 0x0F);

    if ((*UBcmdIndex > 0) && (*UBcmdIndex > *UBcmdIndexMax)) {
        for (i = 0; i < size; i++)
            UBcmd->Words32[i] = UBcmdBlock[i];
        *UBcmdIndex    = -1;
        *UBcmdIndexMax = -2;
        return i;
    }
    return 0;
}

int TC_IsSendUBcmdBlockAllowed(int16 *UBcmdIndex, int16 *UBcmdIndexMax)
{
    if (gZaxnetAllowTCTX == 0)
        return 0;
    if (*UBcmdIndex > *UBcmdIndexMax)
        return 1;
    return 0;
}

int TC_SendUBcmdBlock(struct UBCMDSTRUCT *UBcmd, int16 *UBcmdIndex, int16 *UBcmdIndexMax, int32 *UBcmdBlock)
{
    int i;
    if (gZaxnetAllowTCTX == 0)
        return 0;

    if (UBcmd->wordcount > MAXUBCMDVALUE)
        UBcmd->wordcount = MAXUBCMDVALUE;

    if (TC_IsSendUBcmdBlockAllowed(UBcmdIndex, UBcmdIndexMax)) {
        for (i = 0; i < UBcmd->wordcount; i++)
            UBcmdBlock[i] = UBcmd->Words32[i];
        *UBcmdIndex    = 0;
        *UBcmdIndexMax = UBcmd->wordcount;
        return *UBcmdIndexMax;
    }
    return 0;
}

int32 TC_InsertUserBitFrame(int16 *UBcmdIndex, int16 *UBcmdIndexMax, int32 *UBcmdBlock, int32 NormalUB32)
{
    int32 UB32send = NormalUB32;
    if (gZaxnetAllowTCTX == 0)
        return NormalUB32;

    if (*UBcmdIndex <= *UBcmdIndexMax) {
        UB32send = UBcmdBlock[*UBcmdIndex];
        *UBcmdIndex = (int16)(*UBcmdIndex + 1);
    }
    return UB32send;
}

int32 TC_ReadInUBcmdBlock_FromTCReader(int16 *UBcmdIndex, int16 *UBcmdIndexMax, int32 *UBcmdBlock, int32 UB32)
{
    static int safe_UB32 = 0;
    if (gZaxnetAllowTCRX == 0) return UB32;

    if ((*UBcmdIndex < 0) && ((UB32 & 0xFFFF0000) == 0xffff0000) && ((UB32 & 0xFF) <= MAXUBCMDVALUE)) {
        *UBcmdIndex    = 0;
        *UBcmdIndexMax = (int16)(UB32 & 0xFF);
        UBcmdBlock[*UBcmdIndex] = UB32;
        *UBcmdIndex = (int16)(*UBcmdIndex + 1);
        return safe_UB32;
    } else if ((*UBcmdIndex > 0) && (*UBcmdIndex <= *UBcmdIndexMax)) {
        UBcmdBlock[*UBcmdIndex] = UB32;
        *UBcmdIndex = (int16)(*UBcmdIndex + 1);
        return safe_UB32;
    } else {
        safe_UB32 = UB32;
    }

    return safe_UB32;
}

/* ---- ERX timecode-output pack for scene and take ---- */

/* ZaxNet_IFB_TO_ZAXNET_TX in the ERX. Eight characters, each pair in a
   16-bit word (first character in the high byte). Those 16-bit words
   are stored low-half first in the 32-bit user-bit word. */
void PackErxSlate(struct UBCMDSTRUCT *UBcmd, int cmd, int group, int unit, int tag, const char *str)
{
    uint16 w[4];
    int i;

    memset(UBcmd, 0, sizeof *UBcmd);
    for (i = 0; i < 4; i++) {
        unsigned c0 = 0, c1 = 0;
        if (str[0]) {
            c0 = (unsigned char)str[0];
            str++;
            if (str[0]) {
                c1 = (unsigned char)str[0];
                str++;
            }
        }
        w[i] = (uint16)((c0 << 8) | c1);
    }
    UBcmd->cmd = (uchar)cmd;
    UBcmd->group = (uchar)group;
    UBcmd->unit = (uchar)unit;
    UBcmd->tag = (uchar)tag;
    UBcmd->wordcount = 4;
    UBcmd->Words32[2] = ((int32)w[1] << 16) | w[0];
    UBcmd->Words32[3] = ((int32)w[3] << 16) | w[2];
    CreateRawUBcmdData(UBcmd);
}

/* Inverse of PackErxSlate's data words. Eight characters, not necessarily terminated early. */
void SlateText(const struct UBCMDSTRUCT *UBcmd, char out[9])
{
    uint16 h[4];
    int i;
    int32 w2 = UBcmd->Words32[2];
    int32 w3 = UBcmd->Words32[3];

    h[0] = (uint16)(w2 & 0xFFFF);
    h[1] = (uint16)((w2 >> 16) & 0xFFFF);
    h[2] = (uint16)(w3 & 0xFFFF);
    h[3] = (uint16)((w3 >> 16) & 0xFFFF);
    for (i = 0; i < 4; i++) {
        out[i * 2]     = (char)(h[i] >> 8);
        out[i * 2 + 1] = (char)(h[i] & 0xff);
    }
    out[8] = 0;
}

/* ---- reader ---- */

struct Reader {
    int16 index;
    int16 index_max;
    int32 block[MAX_UBCMDFRAME16];
};

static void reader_init(struct Reader *r)
{
    TC_Init_ZaxNet(&r->index, &r->index_max, r->block);
}

/* Returns 1 when a block is finished. A finished block has swallowed
   one extra frame after the checksummed words; that frame is not
   returned and is not a user-bit value. See the README. */
static int reader_feed(struct Reader *r, uint32 ub, struct UBCMDSTRUCT *out, int *checksum)
{
    TC_ReadInUBcmdBlock_FromTCReader(&r->index, &r->index_max, r->block, (int32)ub);
    if (TC_GetUBcmdBlock(out, &r->index, &r->index_max, r->block)) {
        *checksum = DecomposeUBcmdBlock(out);
        return 1;
    }
    return 0;
}

static int frame_was_captured(int16 before, int16 after, int got_block)
{
    return got_block || before != after;
}

static void print_text(const char *label, const char *s, int n, int stop_at_nul)
{
    int i, end = n;
    if (stop_at_nul) {
        end = 0;
        while (end < n && s[end])
            end++;
    } else {
        while (end > 0 && s[end - 1] == 0)
            end--;
    }
    fputs(label, stdout);
    fputc('"', stdout);
    for (i = 0; i < end; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 32 && c < 127)
            fputc(c, stdout);
        else
            printf("\\x%02X", c);
    }
    fputs("\"\n", stdout);
}

static void print_block(const struct UBCMDSTRUCT *cmd, int checksum)
{
    int i;
    char text[80];
    struct UBCMDSTRUCT copy = *cmd;

    printf("UBCMD %s (0x%02X)  tag=%u  group=%u  unit=%u  words=%u  checksum=%s%d\n",
           GetUBCMDstring(cmd->cmd), cmd->cmd,
           cmd->tag, cmd->group, cmd->unit, cmd->wordcount,
           checksum == 0 ? "ok " : "BAD ", checksum);

    for (i = 0; i < cmd->wordcount && i < 16; i++)
        printf("  [%d] %08X\n", i, (unsigned)cmd->Words32[i]);

    if (cmd->wordcount >= 3) {
        uint32 data = (uint32)cmd->Words32[2];
        printf("  top byte %u   high 16 bits 0x%04X\n",
               (data >> 24) & 0xff, (data >> 16) & 0xffff);
        if (cmd->cmd == UBCMD_GAIN)
            printf("  gain %.2f dB (quarter-dB steps)\n", ((data >> 24) & 0xff) / 4.0);
        if (cmd->cmd == UBCMD_CHANNEL)
            printf("  channel %.1f MHz (high 16 bits are dekaHz) or EU channel number\n",
                   ((data >> 16) & 0xffff) / 10.0);
    }

    ExtractStringFromUBcmdBlock(text, &copy);
    if (cmd->cmd >= UBCMD_SCENE && cmd->cmd <= 5)
        print_text("  text ", text, (int)sizeof text, 1);

    if ((cmd->cmd == UBCMD_SCENE || cmd->cmd == UBCMD_TAKE) && cmd->wordcount >= 4) {
        char slate[9];
        SlateText(cmd, slate);
        print_text("  slate ", slate, 8, 0);
    }
}

/* Walk the writer the way UpdateLTCBits does: one call of
   TC_InsertUserBitFrame per LTC frame, including the extra frame
   past the checksummed words. */
static int emit_frames(struct UBCMDSTRUCT *cmd, uint32 *out, int cap)
{
    int16 index = -1, index_max = -2;
    int32 block[MAX_UBCMDFRAME16];
    int n = 0;
    int i;

    for (i = 0; i < MAX_UBCMDFRAME16; i++)
        block[i] = 0;
    if (!TC_SendUBcmdBlock(cmd, &index, &index_max, block))
        return -1;
    while (index <= index_max && n < cap)
        out[n++] = (uint32)TC_InsertUserBitFrame(&index, &index_max, block, 0);
    return n;
}

static int parse_word(const char *line, uint32 *ub)
{
    char buf[64];
    char *w = buf;
    const char *p = line;
    char *end;
    unsigned long v;

    while (*p && isspace((unsigned char)*p))
        p++;
    if (*p == 0 || *p == '#')
        return 0;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
        p += 2;

    while (*p && *p != '#' && !isspace((unsigned char)*p)) {
        if (*p == ':' || *p == '-') {
            p++;
            continue;
        }
        if (w - buf >= (int)sizeof buf - 1)
            return -1;
        *w++ = *p++;
    }
    *w = 0;
    if (buf[0] == 0)
        return 0;
    v = strtoul(buf, &end, 16);
    if (end == buf || *end != 0)
        return -1;
    *ub = (uint32)v;
    return 1;
}

static void decode_stream(FILE *fp, const char *name)
{
    struct Reader reader;
    char line[256];
    int lineno = 0;

    reader_init(&reader);
    printf("# %s\n", name);
    while (fgets(line, sizeof line, fp)) {
        uint32 ub = 0;
        int got;
        struct UBCMDSTRUCT cmd;
        int checksum = 0;
        int16 before;
        int rc;

        lineno++;
        rc = parse_word(line, &ub);
        if (rc == 0)
            continue;
        if (rc < 0) {
            printf("line %d: not a hex user-bit word\n", lineno);
            continue;
        }

        before = reader.index;
        got = reader_feed(&reader, ub, &cmd, &checksum);
        if (got)
            print_block(&cmd, checksum);
        else if (!frame_was_captured(before, reader.index, got))
            printf("user %08X\n", ub);
    }
}

static int g_fails;

static void expect(int cond, const char *what)
{
    if (!cond) {
        fprintf(stderr, "FAIL %s\n", what);
        g_fails++;
    }
}

static void feed_all(struct Reader *r, const uint32 *frames, int n, struct UBCMDSTRUCT *cmd, int *checksum, int *got)
{
    int i;
    *got = 0;
    for (i = 0; i < n; i++) {
        int16 before = r->index;
        int hit = reader_feed(r, frames[i], cmd, checksum);
        if (hit)
            *got = 1;
        else if (!frame_was_captured(before, r->index, hit))
            printf("user %08X\n", frames[i]);
    }
}

static void self_test(void)
{
    struct Reader reader;
    struct UBCMDSTRUCT cmd, decoded;
    uint32 frames[32];
    int n, got, checksum;
    char text[80];
    char slate[9];

    g_fails = 0;
    reader_init(&reader);

    memset(&cmd, 0, sizeof cmd);
    cmd.tag = 7;
    cmd.group = 1;
    cmd.unit = 5;
    cmd.cmd = UBCMD_GAIN;
    cmd.wordcount = 3;
    cmd.Words32[2] = 100 << 24;
    CreateRawUBcmdData(&cmd);
    n = emit_frames(&cmd, frames, 32);
    expect(n == 4, "GAIN emits wordcount+1 frames");
    feed_all(&reader, frames, n, &decoded, &checksum, &got);
    expect(got == 1, "GAIN decoded");
    expect(checksum == 0, "GAIN checksum");
    expect(decoded.cmd == UBCMD_GAIN && decoded.group == 1 && decoded.unit == 5 && decoded.tag == 7,
           "GAIN fields");
    expect(((decoded.Words32[2] >> 24) & 0xff) == 100, "GAIN byte");
    print_block(&decoded, checksum);

    memset(&cmd, 0, sizeof cmd);
    cmd.tag = 2;
    cmd.group = 0;
    cmd.unit = 0;
    cmd.cmd = UBCMD_SCENE;
    BuildStringUBcmd(&cmd, "12A");
    n = emit_frames(&cmd, frames, 32);
    feed_all(&reader, frames, n, &decoded, &checksum, &got);
    ExtractStringFromUBcmdBlock(text, &decoded);
    expect(got == 1 && checksum == 0, "SCENE checksum");
    expect(strcmp(text, "12A") == 0, "SCENE text");
    print_block(&decoded, checksum);

    PackErxSlate(&cmd, UBCMD_TAKE, 3, 9, 4, "T004");
    n = emit_frames(&cmd, frames, 32);
    expect(n == 5, "ERX TAKE emits 5 frames");
    feed_all(&reader, frames, n, &decoded, &checksum, &got);
    SlateText(&decoded, slate);
    expect(got == 1 && checksum == 0, "ERX TAKE checksum");
    expect(strcmp(slate, "T004") == 0, "ERX TAKE slate text");
    print_block(&decoded, checksum);

    /* Ordinary user bits, then a word that looks almost like a header. */
    {
        int16 before = reader.index;
        got = reader_feed(&reader, 0x0A0B0C0D, &decoded, &checksum);
        expect(!got && !frame_was_captured(before, reader.index, got), "plain user bits pass through");
        before = reader.index;
        got = reader_feed(&reader, 0xFFFF0010, &decoded, &checksum);
        expect(!got && !frame_was_captured(before, reader.index, got), "size 16 is not a header");
    }

    /* Flip a payload byte. The block still closes; the checksum must fail. */
    memset(&cmd, 0, sizeof cmd);
    cmd.tag = 1;
    cmd.group = 1;
    cmd.unit = 1;
    cmd.cmd = UBCMD_TRANSPORT;
    cmd.wordcount = 3;
    cmd.Words32[2] = 3 << 24;
    CreateRawUBcmdData(&cmd);
    cmd.Words32[2] ^= 0x01000000;
    n = emit_frames(&cmd, frames, 32);
    feed_all(&reader, frames, n, &decoded, &checksum, &got);
    expect(got == 1 && checksum != 0, "damaged block fails checksum");

    if (g_fails) {
        fprintf(stderr, "%d self-test check(s) failed\n", g_fails);
        exit(1);
    }
    printf("self-test ok\n");
}

static void dump_sample(void)
{
    struct UBCMDSTRUCT cmd;
    uint32 frames[32];
    int n, i;

    printf("# Nova GAIN, group 1, unit 5, raw code 100 (25.00 dB). The last word\n");
    printf("# of each command is the extra frame the LTC writer emits.\n");
    memset(&cmd, 0, sizeof cmd);
    cmd.tag = 7;
    cmd.group = 1;
    cmd.unit = 5;
    cmd.cmd = UBCMD_GAIN;
    cmd.wordcount = 3;
    cmd.Words32[2] = 100 << 24;
    CreateRawUBcmdData(&cmd);
    n = emit_frames(&cmd, frames, 32);
    for (i = 0; i < n; i++)
        printf("%08X\n", frames[i]);

    printf("# user bits between commands\n");
    printf("0A0B0C0D\n");

    printf("# Nova SCENE string \"12A\"\n");
    memset(&cmd, 0, sizeof cmd);
    cmd.tag = 2;
    cmd.group = 0;
    cmd.unit = 0;
    cmd.cmd = UBCMD_SCENE;
    BuildStringUBcmd(&cmd, "12A");
    n = emit_frames(&cmd, frames, 32);
    for (i = 0; i < n; i++)
        printf("%08X\n", frames[i]);

    printf("# ERX timecode-port TAKE \"T004\" (16-bit pairs, low half first)\n");
    PackErxSlate(&cmd, UBCMD_TAKE, 3, 9, 4, "T004");
    n = emit_frames(&cmd, frames, 32);
    for (i = 0; i < n; i++)
        printf("%08X\n", frames[i]);
}

int main(int argc, char **argv)
{
    if (argc >= 2 && strcmp(argv[1], "--selftest") == 0) {
        self_test();
        return 0;
    }
    if (argc >= 2 && strcmp(argv[1], "--dump-sample") == 0) {
        dump_sample();
        return 0;
    }
    if (argc >= 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        fprintf(stderr,
                "usage: ubcmd_demo [--selftest | --dump-sample | file]\n"
                "  no file    read user-bit words from stdin\n"
                "  file       one 8-digit hex word per LTC frame\n");
        return 0;
    }

    if (argc >= 2) {
        FILE *fp = fopen(argv[1], "r");
        if (!fp) {
            fprintf(stderr, "cannot open %s\n", argv[1]);
            return 1;
        }
        decode_stream(fp, argv[1]);
        fclose(fp);
        return 0;
    }

    decode_stream(stdin, "stdin");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-only */
/* EP4 IN. TIMER5 only consumes stereo frames published by the audio ISR, which also sets the pace. */
#define CAP_N 1024u
#define CAP_TARGET 320                  /* frames waiting as a block starts */
#define CAP_PACE 30106                  /* 44117.6 Hz: frames a second above 44 a packet, Q8 */
#define CAP_DRIFT (100*256*16384)       /* at most 100 frames a second */
static uint32_t cap_ring[CAP_N], cap_two[2][CAP_MAX_FRAMES+1u];
static struct {
    volatile uint32_t w, r;
    volatile uint8_t alt;
    uint8_t primed, turn, packets, late; /* late: frames the host has had without a packet */
    uint32_t phase, underruns, overruns, missed;
    int32_t fill_q8, drift;
    volatile int32_t pace;
} cap = {.pace=CAP_PACE};

static void capture_stream(uint32_t alt)
{
    sie_wr(S_INDEX, 4);
    sie_wr(S_TXMAXP, 0xFF);
    sie_wr(S_TXCSR1, 0x48);
    sie_wr(S_TXCSR2, 0x40);
    cap.r=cap.w;
    cap.primed=0;
    cap.phase=0;
    cap.fill_q8=0;
    cap.underruns=cap.overruns=cap.missed=0;
    cap.packets=0;
    cap.alt=(uint8_t)alt;
}
/* Gaps in this recording: the ring ran dry or full, or a USB frame went by with no packet. */
uint32_t usb_capture_gaps(void)
{
    return cap.underruns+cap.overruns+cap.missed;
}
int usb_capture_active(void)
{
    return cap.alt && !usb.suspended && usb.up;
}
void usb_capture_write(const int32_t *pcm, uint32_t frames)
{
    if (!usb_capture_active())
        return;
    uint32_t w=cap.w;
    if (frames>CAP_N-(w-cap.r)) {
        cap.overruns++;
        return;
    }
    for (uint32_t i=0;i<frames;i++)
        cap_ring[(w+i)&(CAP_N-1)]=(uint16_t)pcm[2*i] | ((uint32_t)pcm[2*i+1]<<16);
    RING_PUBLISH();
    cap.w=w+frames;
}

/* The audio ISR, once a block and before it renders. A phone reads each sample just after it expects it, so the
 * packets must follow an even clock: a pace that wavers leaves short silences in the recording. The fill is therefore
 * only looked at here, where the I2S clock alone sets the time and the load of the render cannot show. */
void capture_block(void)
{
    if (!usb_capture_active())
        return;
    int32_t fill=(int32_t)(cap.w-cap.r);
    if (!cap.primed) {
        if (fill<CAP_TARGET)
            return;
        cap.r=cap.w-CAP_TARGET;
        cap.fill_q8=0;
        RING_PUBLISH();
        cap.primed=1;
        return;
    }
    cap.fill_q8+=((fill-CAP_TARGET)*256-cap.fill_q8)/64;
    int32_t drift=cap.drift+cap.fill_q8;    /* what the two clocks differ by, learned over seconds and kept */
    cap.drift=drift>CAP_DRIFT ? CAP_DRIFT : drift<-CAP_DRIFT ? -CAP_DRIFT : drift;
    int32_t pace=CAP_PACE+cap.fill_q8/4+cap.drift/16384;
    cap.pace=pace<0 ? 0 : pace>256000 ? 256000 : pace;
}

/* 44/45 frame packets at that pace. Never resample or split a frame. */
static void capture_service(void)
{
    if (!cap.alt || !usb.up || !usb.config || usb.suspended)
        return;
    sie_wr(S_INDEX, 4);
    if (sie_rd(S_TXCSR1) & 1u)
        return; /* the last packet has not gone out */
    /* Fill the other buffer: the DMA may still be reading the one just sent. */
    uint32_t *cap_tx=cap_two[cap.turn^=1];
    uint8_t late=(uint8_t)(sie_rd(S_FRAME1)-++cap.packets);
    if (!cap.primed)
        cap.late=late;
    else if ((int8_t)(late-cap.late)>0) {
        cap.missed+=(uint8_t)(late-cap.late);
        cap.late=late;
    }
    uint32_t r=cap.r, available=cap.w-r;
    cap.phase+=(uint32_t)cap.pace;
    uint32_t n=44;
    if (cap.phase>=256000u) {
        cap.phase-=256000u;
        n++;
    }
    if (cap.primed && available<n) {
        cap.underruns++;
        cap.primed=0;
        cap.fill_q8=0;
        cap.r=cap.w;
    }
    if (cap.primed) {
        for (uint32_t i=0;i<n;i++)
            cap_tx[i]=cap_ring[(r+i)&(CAP_N-1)];
        RING_PUBLISH();
        cap.r=r+n;
    } else {
        for (uint32_t i=0;i<n;i++)
            cap_tx[i]=0;
    }
    fm1_usb_ep4_send(cap_tx,n*sizeof *cap_tx);
    sie_wr(S_TXCSR1,1);
}

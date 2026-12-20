/* SPDX-License-Identifier: GPL-3.0-only */
/* EP4 IN. TIMER5 only consumes stereo frames published by the audio ISR. */
#define CAP_N 1024u
static uint32_t cap_ring[CAP_N], cap_tx[CAP_MAX_FRAMES+1u];
static struct {
    volatile uint32_t w, r;
    volatile uint8_t alt;
    uint8_t primed;
    uint32_t phase, underruns, overruns;
    int32_t fill_q8;
} cap;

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
    cap.alt=(uint8_t)alt;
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

/* Follow the I2S clock (~44118 Hz) with 44/45 frame packets. Smooth the
 * render-block ripple over 64 packets. Never resample or split a frame. */
static void capture_service(void)
{
    if (!cap.alt || !usb.up || !usb.config || usb.suspended)
        return;
    sie_wr(S_INDEX, 4);
    if (sie_rd(S_TXCSR1) & 1u)
        return; /* DMA still owns cap_tx */
    uint32_t r=cap.r, available=cap.w-r;
    if (!cap.primed && available>=512u)
        cap.primed=1;
    if (cap.primed)
        cap.fill_q8+=(((int32_t)available-400)*256-cap.fill_q8)>>6;
    int32_t extra=100+(cap.fill_q8>>7);
    cap.phase+=extra<0 ? 0u : extra>1000 ? 1000u : (uint32_t)extra;
    uint32_t n=44;
    if (cap.phase>=1000) {
        cap.phase-=1000;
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

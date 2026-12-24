# Heap-friendly demos for KIT_PSE84_AI MicroPython + 2.8" ST7789P3 TFT
import math, time, gc, framebuf
from machine import I2C
import tft as T

def diag(d):
    d.set_rot(1); d.fill(T.BLACK)
    d.fill_rect(0, 0, d.w, 30, T.DKGRAY)
    d.text("%s %s" % (d.drv.upper(), d.id.hex().upper()), 8, 7, T.CYAN, T.DKGRAY, 2)
    bars = (("R",T.RED),("G",T.GREEN),("B",T.BLUE),("W",T.WHITE),
            ("C",T.CYAN),("M",T.MAGENTA),("Y",T.YELLOW),("K",T.BLACK))
    bw = d.w // 8
    for i, (lbl, col) in enumerate(bars):
        d.fill_rect(i*bw, 34, bw, 112, col)
        d.text(lbl, i*bw+12, 152, T.WHITE if col==T.BLACK else col, T.BLACK, 2)
    # Gradient strip (row buffer)
    gb = bytearray(d.w * 2)
    for x in range(d.w):
        r = 255 * x // (d.w - 1)
        g = 255 - abs(510 * x // (d.w - 1) - 255)
        b = 255 - r
        c = T.rgb565(r, g, b, swap=False)
        gb[x*2] = c >> 8; gb[x*2+1] = c & 255
    for y in range(174, 200):
        d.blit(gb, 0, y, d.w, 1)
    d.text("INV:%d BGR:%d %dMHz" % (d.inv, d.bgr, d.baud//1000000), 8, 210, T.WHITE, T.BLACK, 2)
    d.rect(0, 0, d.w, d.h, T.WHITE, 2)
    d.fill_rect(0, 0, 10, 10, T.RED)
    d.fill_rect(d.w-10, 0, 10, 10, T.GREEN)
    d.fill_rect(0, d.h-10, 10, 10, T.BLUE)
    d.fill_rect(d.w-10, d.h-10, 10, 10, T.YELLOW)
    print("DIAG OK", d.drv, d.id.hex(), "heap_free=", gc.mem_free())

def bench(d, rates=(10_000_000, 20_000_000, 25_000_000, 33_000_000, 40_000_000)):
    orig = d.baud
    for r in rates:
        try:
            d._init_spi(r)
            t0 = time.ticks_ms()
            for c in (T.RED, T.GREEN, T.BLUE, T.BLACK):
                d.fill(c)
            dt = time.ticks_diff(time.ticks_ms(), t0)
            fps = 4000.0 / max(1, dt)
            mbs = (4 * d.w * d.h * 2) / (max(1, dt) * 1000.0)
            print("SPI %4.1f MHz: %4d ms | %5.2f FPS | %4.2f MB/s" % (r/1e6, dt, fps, mbs))
        except Exception as e:
            print("SPI %4.1f MHz ERR:" % (r/1e6), e)
    d._init_spi(orig)

def art(d, frames=30):
    d.set_rot(1); d.fill(T.BLACK)
    d.text("SYNTH SPECTRUM", 16, 12, T.CYAN, T.BLACK, 2)
    cw, ch = 320, 40  # tiny 25.6 KB? no 25600B! Use 160x48 = 15360B or direct bars
    gc.collect()
    pal = [T.rgb565(int(127+127*math.sin(i*0.39)),
                    int(127+127*math.sin(i*0.39+2.09)),
                    int(127+127*math.sin(i*0.39+4.19)), False) for i in range(16)]
    t0 = time.ticks_ms()
    prev = [0]*16
    for f in range(frames):
        p = f * 0.3
        for i in range(16):
            h = int(20 + 130 * (0.5 + 0.5 * math.sin(p + i * 0.45) * math.cos(p * 0.4 + i * 0.2)))
            x = i * 20 + 2
            if h > prev[i]:
                d.fill_rect(x, 220 - h, 16, h - prev[i], pal[(f + i) & 15])
            elif h < prev[i]:
                d.fill_rect(x, 220 - prev[i], 16, prev[i] - h, T.BLACK)
            prev[i] = h
    dt = time.ticks_diff(time.ticks_ms(), t0)
    print("ART OK: %d frames in %d ms (%.1f FPS)" % (frames, dt, frames*1000.0/max(1,dt)))

def waterfall(d, steps=90):
    d.set_rot(0); d.fill(T.BLACK)
    top = 28
    d.fill_rect(0, 0, 240, top, T.DKGRAY)
    d.text("HW SCROLL", 48, 6, T.YELLOW, T.DKGRAY, 2)
    d.scroll_def(top, 320 - top, 0)
    row = bytearray(240 * 2)
    vsp = top
    t0 = time.ticks_ms()
    for s in range(steps):
        for x in range(0, 240, 2):
            v = 0.5 + 0.5 * math.sin(s * 0.16 + x * 0.06) * math.cos(s * 0.08 - x * 0.03)
            r = int(255 * max(0, min(1, v * 1.8 - 0.3)))
            g = int(255 * max(0, min(1, 1 - abs(v - 0.5) * 2.4)))
            b = int(255 * max(0, min(1, 1 - v * 1.3)))
            c = T.rgb565(r, g, b, False)
            hi, lo = c >> 8, c & 255
            row[x*2]=hi; row[x*2+1]=lo; row[x*2+2]=hi; row[x*2+3]=lo
        d.blit(row, 0, vsp, 240, 1)
        vsp = top if vsp + 1 >= 320 else vsp + 1
        d.scroll(vsp)
    d.scroll(0); d.scroll_def(0, 320, 0)
    dt = time.ticks_diff(time.ticks_ms(), t0)
    print("WATERFALL OK: %d lines in %d ms" % (steps, dt))

def hud(d, n=10):
    d.set_rot(1); d.fill(T.BLACK)
    d.fill_rect(0, 0, d.w, 28, T.DKGRAY)
    d.text("SENSOR HUD", 8, 6, T.CYAN, T.DKGRAY, 2)
    i2c = I2C(scl="P8_0", sda="P8_1", freq=400_000)
    devs = i2c.scan()
    print("I2C:", [hex(a) for a in devs])
    d.text("I2C:" + " ".join("%02X"%a for a in devs), 8, 210, T.GRAY, T.BLACK, 2)
    if 0x68 in devs:
        bid = i2c.readfrom_mem(0x68, 0x00, 1)[0]
        d.text("BMI270: 0x%02X" % bid, 8, 174, T.YELLOW, T.BLACK, 2)
    if 0x44 in devs:
        for i in range(n):
            i2c.writeto(0x44, b"\xFD"); time.sleep_ms(10)
            raw = i2c.readfrom(0x44, 6)
            t = -45.0 + 175.0 * ((raw[0]<<8)|raw[1]) / 65535.0
            rh = max(0, min(100, -6.0 + 125.0 * ((raw[3]<<8)|raw[4]) / 65535.0))
            d.text("T  %5.2f C " % t, 8, 48, T.ORANGE, T.BLACK, 2)
            bt = int(max(0, min(1, (t-15)/40)) * 300)
            d.fill_rect(8, 72, bt, 14, T.ORANGE); d.fill_rect(8+bt, 72, 300-bt, 14, T.DKGRAY)
            d.text("RH %5.1f %% " % rh, 8, 108, T.CYAN, T.BLACK, 2)
            br = int(rh * 3)
            d.fill_rect(8, 132, br, 14, T.CYAN); d.fill_rect(8+br, 132, 300-br, 14, T.DKGRAY)
            time.sleep_ms(150)
    print("HUD OK")

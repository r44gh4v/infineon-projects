# Compact ST7789/ST7789P3/ILI9341 SPI TFT driver for KIT_PSE84_AI MicroPython
# Optimized for the ~46 KB free heap on MicroPython 1.29.0-preview.
# J14 3.3V wiring: SCK=P16_0 MOSI=P16_1 MISO=P16_2 CS=P16_3 DC=P16_4 RST=P16_6

import time, struct, framebuf
from machine import Pin, SPI

BLACK=0x0000; WHITE=0xFFFF; RED=0xF800; GREEN=0x07E0; BLUE=0x001F
CYAN=0x07FF; MAGENTA=0xF81F; YELLOW=0xFFE0; ORANGE=0xFD20; DKGRAY=0x2104; GRAY=0x8410

def rgb565(r, g, b, swap=True):
    c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
    return ((c & 0xFF) << 8) | (c >> 8) if swap else c

def _s16(c):
    return ((c & 0xFF) << 8) | ((c >> 8) & 0xFF)

class TFT:
    def __init__(self, sck="P16_0", mosi="P16_1", miso="P16_2",
                 cs="P16_3", dc="P16_4", rst="P16_6",
                 baud=25_000_000, rot=1, driver="auto", inv=None, bgr=False):
        self.bw, self.bh = 240, 320
        self.w, self.h = 240, 320
        self.bgr = bgr
        self._sck, self._mosi, self._miso = sck, mosi, miso
        self.cs = Pin(cs, Pin.OUT, value=1)
        self.dc = Pin(dc, Pin.OUT, value=1)
        self.rst = Pin(rst, Pin.OUT, value=1) if rst else None
        self.baud = baud
        self.spi = None
        self._c1 = bytearray(1)
        self._w4 = bytearray(4)
        self._buf = bytearray(320 * 2 * 4)  # 2560 B (4 rows) — heap-friendly
        self._init_spi(baud)
        self.reset()
        if driver == "auto" and miso:
            self.drv, self.id = self._probe()
        else:
            self.drv, self.id = ("st7789p3" if driver == "auto" else driver), b""
        self.inv = (self.drv == "st7789") if inv is None else inv
        self._init_panel()
        self.set_rot(rot)
        self.set_inv(self.inv)
        self.fill(BLACK)

    def _init_spi(self, baud):
        if self.spi:
            self.spi.deinit()
        kw = dict(baudrate=baud, polarity=0, phase=0, bits=8, firstbit=SPI.MSB,
                  sck=self._sck, mosi=self._mosi)
        if self._miso:
            kw["miso"] = self._miso
        self.spi = SPI(**kw)
        self.baud = baud

    def reset(self):
        if self.rst:
            self.rst(1); time.sleep_ms(10)
            self.rst(0); time.sleep_ms(20)
            self.rst(1); time.sleep_ms(150)

    def _probe(self):
        self.spi.deinit(); self.spi = None
        sck = Pin(self._sck, Pin.OUT, value=0)
        mosi = Pin(self._mosi, Pin.OUT, value=0)
        miso = Pin(self._miso, Pin.IN)
        def tx(b):
            for i in range(7, -1, -1):
                mosi((b >> i) & 1); sck(1); sck(0)
        def rd(reg, n=3):
            self.cs(0); self.dc(0); tx(reg); self.dc(1)
            sck(1); sck(0)  # MIPI DBI dummy clock
            out = bytearray(n)
            for j in range(n):
                v = 0
                for _ in range(8):
                    v = (v << 1) | miso(); sck(1); sck(0)
                out[j] = v
            self.cs(1)
            return bytes(out)
        id04 = rd(0x04, 3)
        idd3 = rd(0xD3, 4)
        self._init_spi(self.baud)
        if id04 == b"\x81\x81\xb3": return "st7789p3", id04
        if id04[:1] == b"\x85": return "st7789", id04
        if idd3[1:3] == b"\x93\x41": return "ili9341", idd3
        return "st7789p3", id04

    def cmd(self, c, data=None):
        self._c1[0] = c
        self.cs(0); self.dc(0); self.spi.write(self._c1)
        if data:
            self.dc(1); self.spi.write(data)
        self.cs(1)

    def _init_panel(self):
        self.cmd(0x11); time.sleep_ms(120)
        self.cmd(0x3A, b"\x55"); time.sleep_ms(10)
        if self.drv == "st7789p3":
            self.cmd(0xB7, b"\x35")  # bench-tuned GCTRL
            self.cmd(0xBB, b"\x16")  # bench-tuned VCOMS (eliminates color spreading)
            self.cmd(0xC6, b"\x1F")  # bench-tuned FRCTRL2 (cleanest scan lines)
        elif self.drv == "st7789":
            self.cmd(0xB2, b"\x0C\x0C\x00\x33\x33")
            self.cmd(0xB7, b"\x35")
            self.cmd(0xBB, b"\x16")
            self.cmd(0xC0, b"\x2C")
            self.cmd(0xC2, b"\x01")
            self.cmd(0xC3, b"\x11")
            self.cmd(0xC4, b"\x20")
            self.cmd(0xC6, b"\x0F")
            self.cmd(0xD0, b"\xA4\xA1")
            self.cmd(0xE0, b"\xD0\x04\x0D\x11\x13\x2B\x3F\x54\x4C\x18\x0D\x0B\x1F\x23")
            self.cmd(0xE1, b"\xD0\x04\x0C\x11\x13\x2C\x3F\x44\x51\x2F\x1F\x1F\x20\x23")
        else:
            self.cmd(0xC0, b"\x23"); self.cmd(0xC1, b"\x10")
            self.cmd(0xC5, b"\x3E\x28"); self.cmd(0xC7, b"\x86")
            self.cmd(0xB1, b"\x00\x18"); self.cmd(0xB6, b"\x08\x82\x27")
        self.cmd(0x13); time.sleep_ms(10)
        self.cmd(0x29); time.sleep_ms(80)

    def set_rot(self, r, bgr=None):
        r &= 3
        if bgr is not None: self.bgr = bgr
        b = 0x08 if self.bgr else 0x00
        self.cmd(0x36, bytes(((0x00|b, 0x60|b, 0xC0|b, 0xA0|b)[r],)))
        self.w, self.h = (self.bh, self.bw) if r in (1, 3) else (self.bw, self.bh)

    def set_inv(self, on):
        self.inv = bool(on)
        self.cmd(0x21 if on else 0x20)

    def set_win(self, x0, y0, x1, y1):
        w = self._w4; c = self._c1
        self.cs(0)
        self.dc(0); c[0] = 0x2A; self.spi.write(c)
        self.dc(1); w[0]=x0>>8; w[1]=x0&255; w[2]=x1>>8; w[3]=x1&255; self.spi.write(w)
        self.dc(0); c[0] = 0x2B; self.spi.write(c)
        self.dc(1); w[0]=y0>>8; w[1]=y0&255; w[2]=y1>>8; w[3]=y1&255; self.spi.write(w)
        self.dc(0); c[0] = 0x2C; self.spi.write(c)
        self.dc(1)

    def blit(self, buf, x, y, w, h):
        self.set_win(x, y, x + w - 1, y + h - 1)
        self.spi.write(buf)
        self.cs(1)

    def fill_rect(self, x, y, w, h, col):
        if x >= self.w or y >= self.h or w <= 0 or h <= 0: return
        if x < 0: w += x; x = 0
        if y < 0: h += y; y = 0
        if x + w > self.w: w = self.w - x
        if y + h > self.h: h = self.h - y
        if w <= 0 or h <= 0: return
        hi, lo = (col >> 8) & 255, col & 255
        tot = w * h * 2
        mv = memoryview(self._buf)
        cl = len(self._buf)
        n = cl if tot >= cl else tot
        for i in range(0, n, 2):
            mv[i] = hi
            if i + 1 < n: mv[i + 1] = lo
        self.set_win(x, y, x + w - 1, y + h - 1)
        rem = tot
        while rem >= cl:
            self.spi.write(self._buf); rem -= cl
        if rem:
            self.spi.write(mv[:rem])
        self.cs(1)

    def fill(self, col): self.fill_rect(0, 0, self.w, self.h, col)

    def rect(self, x, y, w, h, col, t=1):
        self.fill_rect(x, y, w, t, col)
        self.fill_rect(x, y+h-t, w, t, col)
        self.fill_rect(x, y, t, h, col)
        self.fill_rect(x+w-t, y, t, h, col)

    def scroll_def(self, top=0, sh=320, bot=0):
        self.cmd(0x33, struct.pack(">HHH", top, sh, bot))

    def scroll(self, vsp):
        self.cmd(0x37, struct.pack(">H", vsp % 320))

    def text(self, s, x, y, fg=WHITE, bg=BLACK, scale=2):
        tw = len(s) * 8
        sb = bytearray(tw * 8 * 2)
        fb = framebuf.FrameBuffer(sb, tw, 8, framebuf.RGB565)
        cfg, cbg = _s16(fg), _s16(bg)
        fb.fill(cbg); fb.text(s, 0, 0, cfg)
        if scale <= 1:
            self.blit(sb, x, y, tw, 8); return
        sw = tw * scale
        out = bytearray(sw * scale * 2)  # one text-pixel row band at a time
        fh, fl = (fg>>8)&255, fg&255
        bh, bl = (bg>>8)&255, bg&255
        for sy in range(8):
            for sx in range(tw):
                is_fg = fb.pixel(sx, sy) != cbg
                hi = fh if is_fg else bh
                lo = fl if is_fg else bl
                bx = sx * scale
                for dx in range(scale):
                    idx = (bx + dx) * 2
                    for dy in range(scale):
                        o = dy * sw * 2 + idx
                        out[o] = hi; out[o + 1] = lo
            self.blit(out, x, y + sy * scale, sw, scale)

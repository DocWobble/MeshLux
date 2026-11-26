#!/usr/bin/env python3
"""Bounded X11 input/capture for an explicitly selected reference display."""
import argparse
import ctypes as c
import ctypes.util

from PIL import Image


class XImage(c.Structure):
    _fields_ = [(name, kind) for name, kind in (
        ("width", c.c_int), ("height", c.c_int), ("xoffset", c.c_int), ("format", c.c_int),
        ("data", c.c_void_p), ("byte_order", c.c_int), ("bitmap_unit", c.c_int),
        ("bitmap_bit_order", c.c_int), ("bitmap_pad", c.c_int), ("depth", c.c_int),
        ("bytes_per_line", c.c_int), ("bits_per_pixel", c.c_int),
        ("red_mask", c.c_ulong), ("green_mask", c.c_ulong), ("blue_mask", c.c_ulong))]


class Display:
    def __init__(self, name):
        self.x = c.CDLL(ctypes.util.find_library("X11"))
        self.test = c.CDLL(ctypes.util.find_library("Xtst"))
        self.x.XOpenDisplay.argtypes = [c.c_char_p]
        self.x.XOpenDisplay.restype = c.c_void_p
        self.d = self.x.XOpenDisplay(name.encode())
        if not self.d:
            raise RuntimeError("Cannot open the specified display")
        for method, args, result in (
            ("XDefaultRootWindow", [c.c_void_p], c.c_ulong),
            ("XDefaultScreen", [c.c_void_p], c.c_int),
            ("XDisplayWidth", [c.c_void_p, c.c_int], c.c_int),
            ("XDisplayHeight", [c.c_void_p, c.c_int], c.c_int),
            ("XStringToKeysym", [c.c_char_p], c.c_ulong),
            ("XKeysymToKeycode", [c.c_void_p, c.c_ulong], c.c_ubyte),
            ("XKeycodeToKeysym", [c.c_void_p, c.c_ubyte, c.c_int], c.c_ulong),
            ("XSync", [c.c_void_p, c.c_int], c.c_int),
            ("XSetInputFocus", [c.c_void_p, c.c_ulong, c.c_int, c.c_ulong], c.c_int),
            ("XRaiseWindow", [c.c_void_p, c.c_ulong], c.c_int),
            ("XMoveResizeWindow", [c.c_void_p, c.c_ulong, c.c_int, c.c_int, c.c_uint, c.c_uint], c.c_int),
        ):
            fn = getattr(self.x, method)
            fn.argtypes, fn.restype = args, result
        self.test.XTestFakeKeyEvent.argtypes = [c.c_void_p, c.c_uint, c.c_int, c.c_ulong]
        self.test.XTestFakeButtonEvent.argtypes = [c.c_void_p, c.c_uint, c.c_int, c.c_ulong]
        self.test.XTestFakeMotionEvent.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_int, c.c_ulong]

    def symbol(self, name):
        symbol = self.x.XStringToKeysym(name.encode())
        code = self.x.XKeysymToKeycode(self.d, symbol)
        if not code:
            raise ValueError("Unknown key: " + name)
        return code

    def hotkey(self, names):
        codes = [self.symbol(name) for name in names]
        try:
            for code in codes:
                self.test.XTestFakeKeyEvent(self.d, code, 1, 0)
        finally:
            for code in reversed(codes):
                self.test.XTestFakeKeyEvent(self.d, code, 0, 0)
        self.x.XSync(self.d, 0)

    def text(self, text):
        shift = self.symbol("Shift_L")
        for char in text:
            if not 32 <= ord(char) <= 126:
                raise ValueError("Only printable ASCII is supported")
            code = self.x.XKeysymToKeycode(self.d, ord(char))
            if not code:
                raise ValueError("Unmapped character")
            shifted = self.x.XKeycodeToKeysym(self.d, code, 0) != ord(char)
            if shifted and self.x.XKeycodeToKeysym(self.d, code, 1) != ord(char):
                raise ValueError("Unsupported keyboard layout")
            if shifted:
                self.test.XTestFakeKeyEvent(self.d, shift, 1, 0)
            self.test.XTestFakeKeyEvent(self.d, code, 1, 0)
            self.test.XTestFakeKeyEvent(self.d, code, 0, 0)
            if shifted:
                self.test.XTestFakeKeyEvent(self.d, shift, 0, 0)
        self.x.XSync(self.d, 0)

    def click(self, x, y, button):
        self.test.XTestFakeMotionEvent(self.d, -1, x, y, 0)
        self.test.XTestFakeButtonEvent(self.d, button, 1, 0)
        self.test.XTestFakeButtonEvent(self.d, button, 0, 0)
        self.x.XSync(self.d, 0)

    def screenshot(self, path):
        screen = self.x.XDefaultScreen(self.d)
        width, height = self.x.XDisplayWidth(self.d, screen), self.x.XDisplayHeight(self.d, screen)
        self.x.XGetImage.argtypes = [c.c_void_p, c.c_ulong, c.c_int, c.c_int, c.c_uint, c.c_uint, c.c_ulong, c.c_int]
        self.x.XGetImage.restype = c.POINTER(XImage)
        self.x.XDestroyImage.argtypes = [c.POINTER(XImage)]
        image = self.x.XGetImage(self.d, self.x.XDefaultRootWindow(self.d), 0, 0, width, height, c.c_ulong(-1).value, 2)
        if not image:
            raise RuntimeError("XGetImage failed")
        try:
            raw = image.contents
            if (raw.bits_per_pixel, raw.byte_order, raw.red_mask, raw.green_mask, raw.blue_mask) != (32, 0, 0xFF0000, 0xFF00, 0xFF):
                raise RuntimeError("Unsupported reference display pixel format")
            data = c.string_at(raw.data, raw.bytes_per_line * height)
            Image.frombytes("RGB", (width, height), data, "raw", "BGRX", raw.bytes_per_line).save(path)
        finally:
            self.x.XDestroyImage(image)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--display", required=True)
    actions = parser.add_subparsers(dest="action", required=True)
    actions.add_parser("screenshot").add_argument("path")
    actions.add_parser("key").add_argument("names", nargs="+")
    actions.add_parser("type").add_argument("text")
    click = actions.add_parser("click")
    click.add_argument("x", type=int)
    click.add_argument("y", type=int)
    click.add_argument("--button", type=int, default=1)
    actions.add_parser("focus").add_argument("window", type=lambda text: int(text, 0))
    resize = actions.add_parser("resize")
    resize.add_argument("window", type=lambda text: int(text, 0))
    for name in ("x", "y", "width", "height"):
        resize.add_argument(name, type=int)
    args = parser.parse_args()
    display = Display(args.display)
    if args.action == "screenshot":
        display.screenshot(args.path)
    elif args.action == "key":
        display.hotkey(args.names)
    elif args.action == "type":
        display.text(args.text)
    elif args.action == "click":
        display.click(args.x, args.y, args.button)
    elif args.action == "focus":
        display.x.XRaiseWindow(display.d, args.window)
        display.x.XSetInputFocus(display.d, args.window, 1, 0)
        display.x.XSync(display.d, 0)
    elif args.action == "resize":
        if args.width <= 0 or args.height <= 0:
            raise ValueError("Window dimensions must be positive")
        display.x.XMoveResizeWindow(display.d, args.window, args.x, args.y, args.width, args.height)
        display.x.XSync(display.d, 0)


if __name__ == "__main__":
    main()

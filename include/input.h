#pragma once
// input.h - global hotkeys via xi2 raw events, mouse moves via xtest.
// raw events reach us no matter which window has focus, and they still get
// delivered to the game too.
#include <X11/Xlib.h>
#include <X11/XKBlib.h>
#include <X11/extensions/XInput2.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/uinput.h>
#include <cstdio>
#include <cstring>

enum : int { BIND_NONE = 0, BIND_KEY = 1, BIND_MOUSE = 2 };

struct Bind {
    int type = BIND_NONE;
    int code = 0;
    bool operator==(const Bind &o) const { return type == o.type && code == o.code; }
};

struct RawInput {
    Display *dpy = nullptr;
    int  xi_opcode = -1;
    bool ok = false;

    bool keyHeld[256] = {};
    bool btnHeld[16]  = {};
    int  presses[64]  = {};      // (type << 16) | code
    int  nPress = 0;

    bool open() {
        dpy = XOpenDisplay(nullptr);
        if (!dpy) return false;
        int ev = 0, err = 0;
        if (!XQueryExtension(dpy, "XInputExtension", &xi_opcode, &ev, &err)) return false;

        int major = 2, minor = 2;
        if (XIQueryVersion(dpy, &major, &minor) != Success) return false;

        unsigned char mask[XIMaskLen(XI_LASTEVENT)] = {};
        XISetMask(mask, XI_RawKeyPress);
        XISetMask(mask, XI_RawKeyRelease);
        XISetMask(mask, XI_RawButtonPress);
        XISetMask(mask, XI_RawButtonRelease);

        XIEventMask em{};
        em.deviceid = XIAllMasterDevices;
        em.mask_len = sizeof mask;
        em.mask     = mask;
        XISelectEvents(dpy, DefaultRootWindow(dpy), &em, 1);
        XSync(dpy, False);
        ok = true;
        return true;
    }

    void poll() {
        nPress = 0;
        if (!ok) return;
        while (XPending(dpy)) {
            XEvent e;
            XNextEvent(dpy, &e);
            if (e.type != GenericEvent) continue;
            XGenericEventCookie *c = &e.xcookie;
            if (c->extension != xi_opcode) continue;
            if (!XGetEventData(dpy, c)) continue;
            XIRawEvent *r = (XIRawEvent *)c->data;

            switch (c->evtype) {
            case XI_RawKeyPress:
                if (r->detail >= 8 && r->detail < 256) {
                    keyHeld[r->detail] = true;
                    if (nPress < 64) presses[nPress++] = (BIND_KEY << 16) | r->detail;
                }
                break;
            case XI_RawKeyRelease:
                if (r->detail < 256) keyHeld[r->detail] = false;
                break;
            case XI_RawButtonPress:
                if (r->detail > 0 && r->detail < 16) {
                    btnHeld[r->detail] = true;
                    if (nPress < 64) presses[nPress++] = (BIND_MOUSE << 16) | r->detail;
                }
                break;
            case XI_RawButtonRelease:
                if (r->detail < 16) btnHeld[r->detail] = false;
                break;
            }
            XFreeEventData(dpy, c);
        }
    }

    bool down(const Bind &b) const {
        if (b.type == BIND_KEY)   return b.code > 0 && b.code < 256 && keyHeld[b.code];
        if (b.type == BIND_MOUSE) return b.code > 0 && b.code < 16  && btnHeld[b.code];
        return false;
    }
};

// xtest motion, needs no write access to the game
typedef int (*PFN_RelMotion)(Display *, int, int, unsigned long);
static PFN_RelMotion g_xtRel = nullptr;

static inline bool xtest_load() {
    if (g_xtRel) return true;
    void *h = dlopen("libXtst.so.6", RTLD_NOW);
    if (!h) h = dlopen("libXtst.so", RTLD_NOW);
    if (!h) return false;
    g_xtRel = (PFN_RelMotion)dlsym(h, "XTestFakeRelativeMotionEvent");
    return g_xtRel != nullptr;
}

static inline bool xtest_move(Display *d, int dx, int dy) {
    if (!g_xtRel || (!dx && !dy)) return false;
    g_xtRel(d, dx, dy, 0);
    XFlush(d);
    return true;
}

// /dev/uinput relative mouse: works on Wayland and X11 (requires root)
struct UInputMouse {
    int fd = -1;

    bool open() {
        if (fd >= 0) return true;
        fd = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK);
        if (fd < 0) return false;

        if (ioctl(fd, UI_SET_EVBIT, EV_REL) < 0 ||
            ioctl(fd, UI_SET_RELBIT, REL_X) < 0 ||
            ioctl(fd, UI_SET_RELBIT, REL_Y) < 0 ||
            ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0 ||
            ioctl(fd, UI_SET_KEYBIT, BTN_LEFT) < 0) {
            ::close(fd);
            fd = -1;
            return false;
        }

        struct uinput_setup usetup{};
        usetup.id.bustype = BUS_USB;
        usetup.id.vendor  = 0x1234;
        usetup.id.product = 0x5678;
        std::snprintf(usetup.name, UINPUT_MAX_NAME_SIZE, "fncheat-mouse");

        if (ioctl(fd, UI_DEV_SETUP, &usetup) < 0 ||
            ioctl(fd, UI_DEV_CREATE) < 0) {
            ::close(fd);
            fd = -1;
            return false;
        }
        return true;
    }

    bool move(int dx, int dy) const {
        if (fd < 0 || (!dx && !dy)) return false;
        struct input_event ev[3]{};
        int n = 0;
        if (dx) {
            ev[n].type = EV_REL; ev[n].code = REL_X; ev[n].value = dx; n++;
        }
        if (dy) {
            ev[n].type = EV_REL; ev[n].code = REL_Y; ev[n].value = dy; n++;
        }
        ev[n].type = EV_SYN; ev[n].code = SYN_REPORT; ev[n].value = 0; n++;
        ssize_t bytes = (ssize_t)(n * sizeof(struct input_event));
        return ::write(fd, ev, (size_t)bytes) == bytes;
    }

    void close() {
        if (fd >= 0) {
            ioctl(fd, UI_DEV_DESTROY);
            ::close(fd);
            fd = -1;
        }
    }
};

static inline const char *bind_name(Display *dpy, const Bind &b) {
    static char buf[48];
    if (b.type == BIND_MOUSE) { snprintf(buf, sizeof buf, "Mouse%d", b.code); return buf; }
    if (b.type == BIND_KEY && b.code > 0) {
        KeySym ks = XkbKeycodeToKeysym(dpy, (KeyCode)b.code, 0, 0);
        const char *s = (ks != NoSymbol) ? XKeysymToString(ks) : nullptr;
        if (s) return s;
        snprintf(buf, sizeof buf, "Key%d", b.code);
        return buf;
    }
    return "NONE";
}

static inline int bind_keycode(Display *dpy, const char *name) {
    KeySym ks = XStringToKeysym(name);
    if (ks == NoSymbol) return 0;
    return (int)XKeysymToKeycode(dpy, ks);
}

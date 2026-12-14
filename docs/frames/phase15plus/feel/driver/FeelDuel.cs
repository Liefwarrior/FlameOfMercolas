// The 250 ms hand: reads the game's own window (PrintWindow) and nothing
// else, answers what it sees a quarter-second late, give or take.
using System;
using System.IO;
using System.Text;
using System.Threading;
using System.Diagnostics;
using System.Collections.Generic;
using System.Runtime.InteropServices;

public static class FeelDuel {
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc f, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
    [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleBitmap(IntPtr dc, int w, int h);
    [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
    [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
    [DllImport("gdi32.dll")] static extern int GetDIBits(IntPtr dc, IntPtr bmp, uint start, uint lines, byte[] bits, ref BMI bi, uint usage);
    [StructLayout(LayoutKind.Sequential)] struct RECT { public int L, T, R, B; }
    [StructLayout(LayoutKind.Sequential)] struct BMI {
        public uint biSize; public int biWidth; public int biHeight; public ushort biPlanes; public ushort biBitCount;
        public uint biCompression; public uint biSizeImage; public int biXPelsPerMeter; public int biYPelsPerMeter;
        public uint biClrUsed; public uint biClrImportant; }

    public static IntPtr Find(uint pid) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((h, l) => {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p == pid && IsWindowVisible(h)) {
                var sb = new StringBuilder(256); GetClassName(h, sb, 256);
                string c = sb.ToString();
                if (c != "ConsoleWindowClass" && c != "IME" && c != "MSCTFIME UI") { found = h; return false; }
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }

    public static byte[] Grab(IntPtr h, out int w, out int ht) {
        RECT r; GetClientRect(h, out r); w = r.R - r.L; ht = r.B - r.T;
        IntPtr wdc = GetDC(h); IntPtr mdc = CreateCompatibleDC(wdc); IntPtr bmp = CreateCompatibleBitmap(wdc, w, ht);
        IntPtr old = SelectObject(mdc, bmp);
        PrintWindow(h, mdc, 3);
        SelectObject(mdc, old);
        var bi = new BMI(); bi.biSize = 40; bi.biWidth = w; bi.biHeight = -ht; bi.biPlanes = 1; bi.biBitCount = 32;
        byte[] buf = new byte[w * ht * 4];
        GetDIBits(mdc, bmp, 0, (uint)ht, buf, ref bi, 0);
        DeleteObject(bmp); DeleteDC(mdc); ReleaseDC(h, wdc);
        return buf;
    }

    public static void SaveBmp(string path, byte[] bgra, int w, int h) {
        using (var fs = new FileStream(path, FileMode.Create)) using (var bw = new BinaryWriter(fs)) {
            bw.Write((byte)'B'); bw.Write((byte)'M'); bw.Write(54 + w * h * 4); bw.Write(0); bw.Write(54);
            bw.Write(40); bw.Write(w); bw.Write(-h); bw.Write((short)1); bw.Write((short)32); bw.Write(0); bw.Write(w*h*4);
            bw.Write(2835); bw.Write(2835); bw.Write(0); bw.Write(0); bw.Write(bgra);
        }
    }

    // ---- what the eye reads -------------------------------------------------
    // ring: 0 none, 1 red (he's coming), 2 gold (he's open), 3 white (clash).
    // Read on the LEFT half of the dotted ring only: the reticle's words sit
    // to the right of centre.
    public struct Read { public int Ring; public int Red, Gold, White; public int NoteEdge; public int Blood; public double Lum; }

    public static Read Look(byte[] b, int w, int h) {
        var o = new Read();
        int cx = w / 2, cy = h / 2, unit = Math.Max(1, h / 180), r = 9 * unit;
        int lo = r - 2 * unit, hi = r + 2 * unit, hiW = r + 6 * unit;
        for (int y = cy - hiW; y <= cy + hiW; y++) for (int x = cx - hiW; x < cx - 2 * unit; x++) {
            int dx = x - cx, dy = y - cy; int d2 = dx * dx + dy * dy;
            if (d2 < lo * lo || d2 > hiW * hiW) continue;
            int i = (y * w + x) * 4; int B = b[i], G = b[i + 1], R = b[i + 2];
            bool narrow = d2 <= hi * hi;
            if (narrow && R > 120 && R - G > 85 && G < 110 && B < 80) o.Red++;
            else if (narrow && R > 160 && G > 120 && G < R - 25 && B < 90 && R - B > 110) o.Gold++;
            else if (R > 235 && G > 230 && B > 200) o.White++;
        }
        int dots = 8;  // the ring pulses: a dim beat still reads as the ring
        o.Ring = o.White > dots ? 3 : o.Gold > dots ? 2 : o.Red > dots ? 1 : 0;
        // The reticle's first line (name, then the note), its right edge.
        o.NoteEdge = -1;
        int y0 = cy - 13 * unit, y1 = cy - 8 * unit;
        for (int x = w - 1; x > cx && o.NoteEdge < 0; x--) for (int y = y0; y <= y1; y++) {
            int i = (y * w + x) * 4; int B = b[i], G = b[i + 1], R = b[i + 2];
            if (R > 170 && G > 165 && B > 140 && R - B < 45) { o.NoteEdge = x; break; }
        }
        // Your blood: the lit run of the bottom-left bar.
        int by = h - 37 * unit / 4;
        for (int x = 6 * unit; x < 55 * unit; x++) {
            int i = (by * w + x) * 4; int B = b[i], G = b[i + 1], R = b[i + 2];
            int mx = Math.Max(R, Math.Max(G, B)), mn = Math.Min(R, Math.Min(G, B));
            if (mx > 120 && mx - mn > 60) o.Blood++;
        }
        long s = 0; for (int i = 0; i < b.Length; i += 64) s += b[i] + b[i + 1] + b[i + 2];
        o.Lum = s / (double)(b.Length / 64) / 3.0;
        return o;
    }

    // ---- the hands ----------------------------------------------------------
    const uint LBD = 0x201, LBU = 0x202, RBD = 0x204, RBU = 0x205, KD = 0x100, KU = 0x101;
    static void Key(IntPtr h, bool down) {  // E
        uint sc = 0x12; IntPtr lp = (IntPtr)(down ? (1 | (sc << 16)) : (1 | (sc << 16) | (3u << 30)));
        PostMessage(h, down ? KD : KU, (IntPtr)0x45, lp);
    }

    class Pending { public long At; public int Ring; public bool Now; }

    // One duel. Returns "won", "lost" or "timeout"; logs every look.
    public static string Fight(uint pid, string outDir, int seconds, int reactMs, int seed, TextWriter log) {
        var rnd = new Random(seed);
        IntPtr win = Find(pid);
        var sw = Stopwatch.StartNew();
        var pending = new Queue<Pending>();
        int seenRing = -1; bool seenNow = false;   // what the eye has
        int myRing = 0; bool myNow = false;        // what the hand acts on
        bool guard = false; long guardAt = 0, lastE = -5000, lmbUpAt = -1, eUpAt = -1;
        int wearEdge = -1, peakBlood = 0, zeroBlood = 0; long gone = -1, lastRingAt = 0;
        int k = 0, answers = 0, guards = 0, embers = 0;
        string result = "timeout";
        while (sw.ElapsedMilliseconds < seconds * 1000L) {
            int w, h; byte[] buf = Grab(win, out w, out h);
            long t = sw.ElapsedMilliseconds;
            var o = Look(buf, w, h);
            if (k % 30 == 0 || (o.Ring != seenRing && k < 240)) SaveBmp(Path.Combine(outDir, string.Format("f{0:D4}.bmp", k)), buf, w, h);
            if (o.Blood > peakBlood) peakBlood = o.Blood;
            bool now = false;
            if (o.NoteEdge > w / 2 + 300 && o.NoteEdge < w - 40) {
                if (wearEdge < 0 || o.NoteEdge > wearEdge) wearEdge = Math.Max(wearEdge, o.NoteEdge);
                now = wearEdge > 0 && o.NoteEdge <= wearEdge - 9 * (h / 180) && o.NoteEdge >= wearEdge - 22 * (h / 180);
            }
            if (o.Ring != 0) lastRingAt = t;
            log.WriteLine("{0} t={1} ring={2} r{3} g{4} w{5} edge={6} wear={7} now={8} blood={9} lum={10:F0} guard={11}",
                k, t, o.Ring, o.Red, o.Gold, o.White, o.NoteEdge, wearEdge, now, o.Blood, o.Lum, guard);
            k++;
            // THE EYE: a change seen now is known a quarter-second from now.
            if (o.Ring != seenRing || now != seenNow) {
                seenRing = o.Ring; seenNow = now;
                pending.Enqueue(new Pending { At = t + reactMs + rnd.Next(-40, 61), Ring = o.Ring, Now = now });
            }
            // THE HAND.
            if (lmbUpAt > 0 && t >= lmbUpAt) { PostMessage(win, LBU, IntPtr.Zero, IntPtr.Zero); lmbUpAt = -1; }
            if (eUpAt > 0 && t >= eUpAt) { Key(win, false); eUpAt = -1; }
            while (pending.Count > 0 && pending.Peek().At <= t) {
                var p = pending.Dequeue();
                int was = myRing; myRing = p.Ring; myNow = p.Now;
                if (myRing == 1 && !guard) {
                    PostMessage(win, RBD, (IntPtr)2, IntPtr.Zero); guard = true; guardAt = t; guards++;
                    log.WriteLine("HAND guard");
                } else if (myRing == 2 && was != 2) {
                    if (guard) { PostMessage(win, RBU, IntPtr.Zero, IntPtr.Zero); guard = false; Thread.Sleep(20); }
                    PostMessage(win, LBD, (IntPtr)1, IntPtr.Zero); lmbUpAt = t + 120; answers++;
                    log.WriteLine("HAND answer");
                }
            }
            if (myNow && t - lastE > 1500) {
                if (guard) { PostMessage(win, RBU, IntPtr.Zero, IntPtr.Zero); guard = false; Thread.Sleep(20); }
                Key(win, true); eUpAt = t + 90; lastE = t; embers++;
                log.WriteLine("HAND ember");
            }
            if (guard && myRing == 0 && t - guardAt > 1200) {
                PostMessage(win, RBU, IntPtr.Zero, IntPtr.Zero); guard = false; log.WriteLine("HAND guard down");
            }
            // THE OUTCOME, off the screen too: the blood bar empty, or the
            // ember spent and no ring nor note for a long beat with blood left.
            if (peakBlood > 0 && o.Blood == 0) { if (++zeroBlood > 15) { result = "lost"; break; } } else zeroBlood = 0;
            // His name on the reticle reads as the note's edge (WEAR HIM DOWN
            // FIRST, or the shorter NOW): once the ember's been opened and
            // neither has been on the reticle for four seconds, he's gone.
            bool tfNote = wearEdge > 0 && o.NoteEdge <= wearEdge && o.NoteEdge >= wearEdge - 22 * (h / 180);
            if (embers > 0 && o.Ring == 0 && !tfNote && o.Blood > 0) {
                if (gone < 0) gone = t; else if (t - gone > 4000) { result = "won"; break; }
            } else gone = -1;
            Thread.Sleep(8);
        }
        if (guard) PostMessage(win, RBU, IntPtr.Zero, IntPtr.Zero);
        log.WriteLine("RESULT {0} looks={1} guards={2} answers={3} embers={4} peakBlood={5}", result, k, guards, answers, embers, peakBlood);
        return result;
    }

    // Stand and look: no hands. A frame is kept every second, and every frame
    // whose edges carry the amber bite-warning.
    public static void Watch(uint pid, string outDir, int seconds, TextWriter log) {
        IntPtr win = Find(pid);
        var sw = Stopwatch.StartNew(); int k = 0;
        while (sw.ElapsedMilliseconds < seconds * 1000L) {
            int w, h; byte[] b = Grab(win, out w, out h);
            int amber = 0;
            for (int y = 0; y < h; y += 2) for (int x = 0; x < w; x += 2) {
                if (y > 16 && y < h - 16 && x > 16 && x < w - 16) { x = w - 18; continue; }
                int i = (y * w + x) * 4; int B = b[i], G = b[i + 1], R = b[i + 2];
                if (R > 200 && G > 110 && G < 190 && B < 70) amber++;
            }
            log.WriteLine("{0} t={1} amber={2}", k, sw.ElapsedMilliseconds, amber);
            if (amber > 40 || k % 30 == 0) SaveBmp(Path.Combine(outDir, string.Format("w{0:D4}.bmp", k)), b, w, h);
            k++; Thread.Sleep(15);
        }
    }
}

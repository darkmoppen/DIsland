using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static class DislandAuditNative
{
    [StructLayout(LayoutKind.Sequential)] public struct Box { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] struct Point { public int X, Y; }
    [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr context);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr hwnd, ref Point point);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr hwnd);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr hwnd,IntPtr insertAfter,int x,int y,int width,int height,uint flags);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern IntPtr WindowFromPoint(Point point);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd, out Box box);
    [DllImport("user32.dll")] static extern int GetWindowRgnBox(IntPtr hwnd, out Box box);
    [DllImport("user32.dll")] static extern IntPtr MonitorFromWindow(IntPtr hwnd, uint flags);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern bool GetMonitorInfo(IntPtr monitor, ref MonitorInfo data);
    [StructLayout(LayoutKind.Sequential)] struct MonitorInfo { public int Size; public Box Monitor, Work; public int Flags; }
    delegate bool WindowCallback(IntPtr hwnd, IntPtr data);
    [DllImport("user32.dll")] static extern bool EnumWindows(WindowCallback callback, IntPtr data);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr hwnd, System.Text.StringBuilder name, int count);
    [DllImport("user32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern IntPtr SendMessageTimeout(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp, uint flags, uint ms, out IntPtr result);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp);
    [DllImport("dwmapi.dll")] static extern int DwmFlush();

    public static void UsePhysicalPixels() { SetThreadDpiAwarenessContext(new IntPtr(-4)); }
    public static IntPtr Find(int pid, string name)
    {
        IntPtr found=IntPtr.Zero;
        EnumWindows(delegate(IntPtr hwnd, IntPtr unused) {
            uint owner;
            GetWindowThreadProcessId(hwnd, out owner);
            if (owner != (uint)pid) return true;
            var value=new System.Text.StringBuilder(128);
            GetClassName(hwnd,value,value.Capacity);
            if (!String.Equals(value.ToString(),name,StringComparison.Ordinal)) return true;
            found=hwnd;
            return false;
        },IntPtr.Zero);
        return found;
    }
    public static bool IsOwner(IntPtr hwnd, int pid)
    {
        uint owner;
        return GetWindowThreadProcessId(hwnd,out owner)!=0 && owner==(uint)pid;
    }
    public sealed class VisibleSurface
    {
        public IntPtr Handle;
        public string ClassName;
        public Box Bounds;
    }
    public static VisibleSurface[] VisibleSurfaces(int pid)
    {
        UsePhysicalPixels();
        var surfaces = new List<VisibleSurface>();
        EnumWindows(delegate(IntPtr hwnd, IntPtr unused) {
            if (!IsOwner(hwnd,pid) || !IsWindowVisible(hwnd) || IsIconic(hwnd)) return true;
            var name = new System.Text.StringBuilder(128);
            GetClassName(hwnd,name,name.Capacity);
            if (!name.ToString().StartsWith("DIsland",StringComparison.OrdinalIgnoreCase)) return true;
            Box bounds, region;
            if (!GetWindowRect(hwnd,out bounds)) return true;
            if (GetWindowRgnBox(hwnd,out region) > 1) {
                bounds.Right = Math.Min(bounds.Right,bounds.Left + region.Right);
                bounds.Bottom = Math.Min(bounds.Bottom,bounds.Top + region.Bottom);
                bounds.Left += Math.Max(0,region.Left);
                bounds.Top += Math.Max(0,region.Top);
            }
            if (bounds.Right > bounds.Left && bounds.Bottom > bounds.Top)
                surfaces.Add(new VisibleSurface { Handle=hwnd,ClassName=name.ToString(),Bounds=bounds });
            return true;
        },IntPtr.Zero);
        return surfaces.ToArray();
    }
    public static bool ForeignForeground(int pid)
    {
        var hwnd=GetForegroundWindow();
        return hwnd==IntPtr.Zero || !IsOwner(hwnd,pid);
    }
    public static void RaiseForCapture(IntPtr hwnd,int pid)
    {
        // Only raise a window belonging to the isolated audit process, without activating it.
        if (IsOwner(hwnd,pid) && IsWindowVisible(hwnd))
            SetWindowPos(hwnd,new IntPtr(-1),0,0,0,0,0x0013);
    }
    public static long Send(IntPtr hwnd, uint msg, long wp, long lp)
    {
        IntPtr result;
        if (hwnd==IntPtr.Zero || SendMessageTimeout(hwnd,msg,new IntPtr(wp),new IntPtr(lp),0x22,1600,out result)==IntPtr.Zero)
            throw new InvalidOperationException("Disland window did not respond to message " + msg);
        return result.ToInt64();
    }
    static int XY(int x,int y) { return ((y & 65535)<<16) | (x & 65535); }
    public static void Click(IntPtr hwnd,int x,int y)
    {
        long point=XY(x,y);
        // Main editor commit, slider capture and button release use normal window handlers.
        Send(hwnd,0x0200,0,point);
        try { Send(hwnd,0x0201,1,point); }
        finally { Send(hwnd,0x0202,0,point); }
    }
    public static void Wheel(IntPtr hwnd,int x,int y,int delta)
    {
        var screen=new Point { X=x,Y=y };
        ClientToScreen(hwnd,ref screen);
        Send(hwnd,0x020A,(delta & 65535)<<16,XY(screen.X,screen.Y));
    }
    public static Box Monitor(IntPtr hwnd)
    {
        var value=new MonitorInfo();
        value.Size=Marshal.SizeOf(typeof(MonitorInfo));
        if(!GetMonitorInfo(MonitorFromWindow(hwnd,2),ref value))
            throw new InvalidOperationException("The Disland monitor could not be identified.");
        return value.Monitor;
    }
    public static void Save(IntPtr hwnd,int pid,int x,int y,int w,int h,string output)
    {
        UsePhysicalPixels();
        if (!IsOwner(hwnd,pid) || !IsWindowVisible(hwnd))
            throw new InvalidOperationException("Disland surface is no longer visible.");
        var monitor=Monitor(hwnd);
        var box=Rectangle.Intersect(new Rectangle(x,y,w,h),
            Rectangle.FromLTRB(monitor.Left,monitor.Top,monitor.Right,monitor.Bottom));
        if (box.Width<2||box.Height<2)
            throw new InvalidOperationException("Disland surface is off screen.");
        var center=new Point { X=box.Left+box.Width/2,Y=box.Top+box.Height/2 };
        var cover=WindowFromPoint(center);
        // WindowFromPoint can legitimately return the desktop for transparent
        // widgets. Catch occluding ordinary application windows for panels.
        if(cover!=IntPtr.Zero&&!IsOwner(cover,pid)){
            var name=new System.Text.StringBuilder(128);
            GetClassName(cover,name,name.Capacity);
            string cl=name.ToString();
            if(cl!="Progman"&&cl!="WorkerW"&&cl!="SysListView32"&&cl!="Shell_TrayWnd"&&cl!="Shell_SecondaryTrayWnd")
                throw new InvalidOperationException("Another window covers the capture area: " + cl);
        }
        DwmFlush();
        using (var bmp=new Bitmap(box.Width,box.Height,PixelFormat.Format32bppRgb)) {
            using (var graphics=Graphics.FromImage(bmp)) {
                graphics.CopyFromScreen(box.Location,System.Drawing.Point.Empty,box.Size,CopyPixelOperation.SourceCopy);
            }
            bmp.Save(output,ImageFormat.Png);
        }
    }
}

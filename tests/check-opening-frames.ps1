param([Parameter(Mandatory=$true)][string]$Root,[switch]$Top)
$ErrorActionPreference='Stop'
Add-Type -ReferencedAssemblies System.Drawing,System.Windows.Forms -TypeDefinition @'
using System;
using System.Drawing;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using System.Threading;
public static class PresentationProbe {
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls,string title);
 [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h,int msg,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,int msg,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int hh,uint flags);
 [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr value);
 [DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(Point screen);
 [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h,ref Point point);
 [DllImport("dwmapi.dll")] public static extern int DwmFlush();
 public static void Run(IntPtr h) {
  Rectangle r=Screen.FromHandle(h).WorkingArea;
  Color bg=Color.FromArgb(40,160,100);
  using(var form=new Form{FormBorderStyle=FormBorderStyle.None,StartPosition=FormStartPosition.Manual,ShowInTaskbar=false,BackColor=bg,Bounds=r,TopMost=true})
  using(var bm=new Bitmap(3,r.Height))
  using(var g=Graphics.FromImage(bm)){
   form.Show(); Application.DoEvents(); SetWindowPos(h,new IntPtr(-1),0,0,0,0,0x13); DwmFlush();
   for(int run=0;run<4;run++){
    int xy=SendMessage(h,0x802C,new IntPtr(55),IntPtr.Zero).ToInt32();
    if(xy==0)throw new Exception("No notch coordinates");
    Point notch=new Point(xy&65535,xy>>16),center=new Point(r.Left+r.Width/2,r.Top+r.Height/2);
    if(!ClientToScreen(h,ref notch)||WindowFromPoint(notch)!=h||WindowFromPoint(center)==h)
     throw new Exception("The collapsed notch did not leave the underlying window clickable");
    var frames=new List<string>();
    for(int i=-1;i<34;i++){
     DwmFlush();g.CopyFromScreen(r.Left+r.Width/2-15,r.Top,0,0,bm.Size);
     int lo=r.Height,hi=-1,solid=0;
     for(int y=0;y<r.Height;y++){
      var c=bm.GetPixel(1,y);
      if(Math.Abs(c.R-bg.R)+Math.Abs(c.G-bg.G)+Math.Abs(c.B-bg.B)>110){lo=Math.Min(lo,y);hi=y;solid++;}
     }
     frames.Add(hi<0?"blank":string.Format("{0}:{1}({2})",lo,hi,solid));
     if(i==-1){
      if(solid<4||hi-lo>r.Height/4)throw new Exception("Cannot isolate the resting notch on the controlled backdrop");
      PostMessage(h,0x0201,new IntPtr(1),new IntPtr(xy));PostMessage(h,0x0202,IntPtr.Zero,new IntPtr(xy));
     }
     if(i==33&&(solid<60||Math.Abs((lo+hi)/2-r.Height/2)>12))
      throw new Exception("The centered panel did not settle on the sampled screen column");
    }
    if(frames.Contains("blank"))throw new Exception("Blank compositor frame on open "+(run+1)+": "+string.Join(" ",frames));
    if(WindowFromPoint(center)!=h||WindowFromPoint(notch)==h)throw new Exception("The centered panel has a stale input region");
    Console.WriteLine("Open {0}: sampled {1} frames without a blank frame",run+1,frames.Count);
    PostMessage(h,0x0100,new IntPtr(27),IntPtr.Zero);Thread.Sleep(900);
   }
  }
 }
}
'@
[void][PresentationProbe]::SetProcessDpiAwarenessContext([IntPtr](-4))
$Root=(Resolve-Path -LiteralPath $Root).Path
$base=Join-Path $env:LOCALAPPDATA 'Temp\opencode'
$leaf=Split-Path $Root -Leaf
if((Split-Path $Root -Parent) -ne $base -or $leaf -notmatch '^disland-release-([0-9a-f]{32})$'){throw 'Use an isolated QA directory from check-release-ui.ps1'}
$id=$Matches[1]
$ini=Join-Path $Root 'settings\settings.ini'
$app=(Resolve-Path -LiteralPath (Join-Path $Root 'dist\DIsland.exe')).Path
if(Get-Process DIsland -ErrorAction SilentlyContinue | Where-Object Path -eq $app){throw 'Close this QA instance before sampling'}
$old=[IO.File]::ReadAllBytes($ini)
$h=[IntPtr]::Zero
try{
 $bottom=if($Top){0}else{1}
 [IO.File]::WriteAllText($ini,"[DIsland]`r`nlayout=1`r`nbottom=$bottom`r`nmaterial=3`r`nautoHide=0`r`ncloseOutside=0`r`nanimations=1`r`ncenteredPanels=1`r`nrevealOnHover=0`r`n",[Text.Encoding]::Unicode)
 $proc=Start-Process $app -PassThru
 for($i=0;$i -lt 120 -and !$h.ToInt64();$i++){Start-Sleep -Milliseconds 40;$h=[PresentationProbe]::FindWindow("DIslandReleaseQa$id","DIsland Release QA $id")}
 if(!$h.ToInt64()){throw 'No fixture'}
 Start-Sleep -Milliseconds 550
 [PresentationProbe]::Run($h)
} finally {
 if($h.ToInt64()){[void][PresentationProbe]::PostMessage($h,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)}
 if($proc){[void]$proc.WaitForExit(5000)}
 [IO.File]::WriteAllBytes($ini,$old)
}

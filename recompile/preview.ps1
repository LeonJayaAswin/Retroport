$ErrorActionPreference='Stop'
Set-Location "$PSScriptRoot/.."
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class Shots{
[DllImport("user32.dll")] public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr c);
[DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint flags);
[DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out RECT r);
[DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h,int id);
[DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h,int msg,IntPtr a,IntPtr b);
public static void click(IntPtr h,int id){ SendMessageW(GetDlgItem(h,id),245,IntPtr.Zero,IntPtr.Zero); }
public struct RECT {public int l,t,r,b;}
}
'@
[Shots]::SetThreadDpiAwarenessContext([IntPtr](-2)) | Out-Null
function Save-Preview($window,$name){
 Start-Sleep -Milliseconds 420
 $r=New-Object Shots+RECT
 [Shots]::GetClientRect($window,[ref]$r)|Out-Null
 $bmp=[Drawing.Bitmap]::new($r.r,$r.b)
 $g=[Drawing.Graphics]::FromImage($bmp)
 $dc=$g.GetHdc()
 [Shots]::PrintWindow($window,$dc,3)|Out-Null
 $g.ReleaseHdc($dc);$g.Dispose()
 $bmp.Save("$pwd/$name.png",[Drawing.Imaging.ImageFormat]::Png)
 $bmp.Dispose()
}
function Start-Studio{
 $p=Start-Process ./RetroPortNative.exe -PassThru
 Start-Sleep -Milliseconds 900
 $p.Refresh()
 if(!$p.MainWindowHandle){throw "No window"}
 return $p
}
$p=Start-Studio
try{
 $h=$p.MainWindowHandle
 [Shots]::click($h,10)
 [Shots]::click($h,20)
 Save-Preview $h 'library'
 [Shots]::click($h,11)
 [Shots]::click($h,21)
 Save-Preview $h 'library-pong'
}finally{$p.CloseMainWindow()|Out-Null;$p.WaitForExit(3000)|Out-Null}
$p=Start-Studio
try{
 $h=$p.MainWindowHandle
 Save-Preview $h 'library-restart'
 [Shots]::click($h,10)
}finally{$p.CloseMainWindow()|Out-Null;$p.WaitForExit(3000)|Out-Null}
Get-FileHash library-pong.png,library-restart.png | Select-Object Hash



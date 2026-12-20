$ErrorActionPreference="Stop"
Set-Location "$PSScriptRoot/.."
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class StudioCheck {
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr w);
 [DllImport("user32.dll",EntryPoint="SendMessageW",CharSet=CharSet.Unicode)] static extern IntPtr Read(IntPtr w,int m,IntPtr n,System.Text.StringBuilder s);
 public static string Caption(IntPtr h,int id){var sb=new System.Text.StringBuilder(4096); Read(GetDlgItem(h,id),13,(IntPtr)4096,sb); return sb.ToString();}
 [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr w,int id);
 [DllImport("user32.dll")] public static extern IntPtr GetLastActivePopup(IntPtr w);
 [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr w);
 [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr w,uint msg,IntPtr a,IntPtr b);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr w,uint msg,IntPtr a,string b);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowExW(IntPtr w,IntPtr prev,string cls,string name);
 public static void Click(IntPtr w,int id){PostMessageW(GetDlgItem(w,id),245,IntPtr.Zero,IntPtr.Zero);}
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr w,System.Text.StringBuilder s,int n);
 public delegate bool Visitor(IntPtr w,IntPtr data);
 [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr w,Visitor v,IntPtr data);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr w,System.Text.StringBuilder s,int n);
 public static bool SetName(IntPtr popup,string file){
  var input=GetDlgItem(popup,1148);
  if(input==IntPtr.Zero)input=GetDlgItem(popup,1152);
  if(input==IntPtr.Zero)EnumChildWindows(popup,(w,arg)=>{var cls=new System.Text.StringBuilder(256);GetClassNameW(w,cls,256);if(cls.ToString()=="Edit"){input=w;return false;}return true;},IntPtr.Zero);
  var sb=new System.Text.StringBuilder(512); GetWindowTextW(popup,sb,512); Console.WriteLine("Dialog: "+sb+" input="+input); if(input==IntPtr.Zero)return false;
  SendMessageW(input,12,IntPtr.Zero,file);return true;
 }
}
'@

function Wait-Ready($h){
 for($i=0;$i -lt 150;$i++){
  Start-Sleep -Milliseconds 250
  if([StudioCheck]::IsWindowEnabled([StudioCheck]::GetDlgItem($h,3))){return}
 }
 throw "Play did not become available"
}
function Open-Studio{
 $p=Start-Process $exe -PassThru
 Start-Sleep -Milliseconds 1100
 $p.Refresh()
 if(!$p.MainWindowHandle){throw 'Missing window'}
 return $p
}

function Import-Disc($h){
 [StudioCheck]::Click($h,1)
 Start-Sleep -Milliseconds 1200
 $popup=[StudioCheck]::GetLastActivePopup($h)
 if(!$popup -or $popup -eq $h){throw 'No import dialog'}
 if(![StudioCheck]::SetName($popup,$cue)){throw 'Missing filename field'}
 [StudioCheck]::Click($popup,1)
 Start-Sleep -Milliseconds 800
}
function Remove-TestEntry($h,$answer){
 [StudioCheck]::Click($h,15)
 Start-Sleep -Milliseconds 500
 $popup=[StudioCheck]::GetLastActivePopup($h)
 if(!$popup -or $popup -eq $h){throw 'No delete confirmation'}
 [StudioCheck]::Click($popup,$answer)
 Start-Sleep -Milliseconds 500
}
$dir=Join-Path $pwd ("tests\library-"+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null
$exe=Join-Path $dir 'RetroPort.exe'
Copy-Item RetroPortNative.exe $exe
$cue=(Resolve-Path games/Tetrade/TETRADE_PSX.cue).Path
$hash=(Get-FileHash $cue).Hash
$target=Join-Path $dir 'exports\Tetrade\Tetrade.exe'
$p=Open-Studio
try{
 $h=$p.MainWindowHandle
 Import-Disc $h
 if(![StudioCheck]::IsWindowEnabled([StudioCheck]::GetDlgItem($h,2))){throw 'Export not available'}
 [StudioCheck]::Click($h,2)
 Wait-Ready $h
 $stamp=(Get-Item $target).LastWriteTimeUtc
 Remove-TestEntry $h 7
 if(![StudioCheck]::IsWindowVisible([StudioCheck]::GetDlgItem($h,3))){throw 'Cancel removed game'}
 Remove-TestEntry $h 6
 if([StudioCheck]::IsWindowVisible([StudioCheck]::GetDlgItem($h,10))){throw 'Entry was not removed'}
}finally{$p.CloseMainWindow()|Out-Null;$p.WaitForExit(3000)|Out-Null}
$p=Open-Studio
try{
 $h=$p.MainWindowHandle
 if([StudioCheck]::IsWindowVisible([StudioCheck]::GetDlgItem($h,10))){throw 'Deleted entry reappeared'}
 Import-Disc $h
 Wait-Ready $h
 if([StudioCheck]::IsWindowVisible([StudioCheck]::GetDlgItem($h,2))){throw 'Unnecessary export available'}
 if((Get-Item $target).LastWriteTimeUtc -ne $stamp -or (Get-FileHash $cue).Hash -ne $hash){throw 'Files changed'}
 if(@(Get-ChildItem "$dir/exports" -Filter *.exe -Recurse).Count -ne 1){throw 'Duplicate export'}
 "PASS: one-click export, cancel, delete, restart, reimport, reuse. Test folder $dir"
}finally{$p.CloseMainWindow()|Out-Null;$p.WaitForExit(3000)|Out-Null}

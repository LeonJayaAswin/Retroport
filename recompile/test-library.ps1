$ErrorActionPreference="Stop"
Set-Location "$PSScriptRoot/.."
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class StudioCheck {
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
 $p=Start-Process ./RetroPort.exe -PassThru
 Start-Sleep -Milliseconds 1100
 $p.Refresh()
 if(!$p.MainWindowHandle){throw 'Missing window'}
 return $p
}
$p=Open-Studio
try{
 $h=$p.MainWindowHandle
 [StudioCheck]::Click($h,11)
 Start-Sleep -Milliseconds 200
 [StudioCheck]::Click($h,20)
 Start-Sleep -Milliseconds 200
 $original=[StudioCheck]::Caption($h,20)
 [StudioCheck]::Click($h,10)
 Start-Sleep -Milliseconds 200
 foreach($n in 1,2){
  [StudioCheck]::Click($h,$n)
  Start-Sleep -Milliseconds 1400
  $popup=[StudioCheck]::GetLastActivePopup($h)
  if(!$popup -or $popup -eq $h){throw "Dialog $n missing"}
  if($n -eq 1 -and ![StudioCheck]::SetName($popup,(Resolve-Path games/template.cue).Path)){throw 'No input'}
  [StudioCheck]::Click($popup,1)
  Start-Sleep -Milliseconds 1100
  Wait-Ready $h
  $active=[StudioCheck]::Caption($h,20)
  if($n -eq 1 -and $active -ne $original){throw "Did not restore Pong: $active / $original"}
  if($n -eq 2 -and ($active -eq $original -or !(Test-Path -LiteralPath $active))){throw "New export not found: $active"}
  Write-Output "Selected $active"
 }
}finally{$p.CloseMainWindow()|Out-Null;$p.WaitForExit(3000)|Out-Null}
$p=Open-Studio
try{
 $h=$p.MainWindowHandle
 if([StudioCheck]::Caption($h,20) -ne $active -or [StudioCheck]::Caption($h,21) -ne $original){throw 'Builds did not persist'}
 if([StudioCheck]::Caption($h,11) -ne 'PSX Pong'){throw 'Game did not persist'}
 Write-Output 'PASS: reimport matched earlier export, new export registered and selection restored'
 [StudioCheck]::Click($h,10);Start-Sleep -Milliseconds 300
}finally{$p.CloseMainWindow()|Out-Null;$p.WaitForExit(3000)|Out-Null}

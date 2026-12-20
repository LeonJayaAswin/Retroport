$ErrorActionPreference="Stop"
Set-Location "$PSScriptRoot/.."
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class StudioCheck {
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
$p=Start-Process ./RetroPort.exe -PassThru
try{
 Start-Sleep -Milliseconds 900
 $p.Refresh()
 $h=$p.MainWindowHandle
 if(!$h){throw 'No studio window'}
 $target="$pwd/games/TETRADE_PSX - Native.exe"
 if(Test-Path -LiteralPath $target){throw "Default export already exists"}
 foreach($n in 1,2){
  if(![StudioCheck]::IsWindowEnabled([StudioCheck]::GetDlgItem($h,$n))){throw "Disabled button $n"}
  [StudioCheck]::Click($h,$n)
  Start-Sleep -Milliseconds 1300
  $popup=[StudioCheck]::GetLastActivePopup($h)
  if(!$popup -or $popup -eq $h){throw "Dialog $n missing"}
  $name=if($n -eq 1){"$pwd/games/Tetrade/TETRADE_PSX.cue"}else{$target}
  if($n -eq 1 -and ![StudioCheck]::SetName($popup,$name.Replace('/','\'))){throw "No filename control in dialog $n"}
  [StudioCheck]::Click($popup,1)
  Start-Sleep -Milliseconds 1200
 }
 for($i=0;$i -lt 90 -and ![StudioCheck]::IsWindowEnabled([StudioCheck]::GetDlgItem($h,3));$i++){Start-Sleep -Milliseconds 500}
 if(!(Test-Path -LiteralPath $target)){throw 'No output'}
 if((Get-Item $target).Length -ne (Get-Item exports/Tetrade/Tetrade.exe).Length){throw 'Output mismatch'}
 if(![StudioCheck]::IsWindowEnabled([StudioCheck]::GetDlgItem($h,3))){throw 'Play disabled'}
 "Desktop import and export passed: $target"
}finally{if(!$p.HasExited){$p.Kill()}}





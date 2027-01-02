# Lanza las pruebas en un escritorio de Windows aparte: aparte.ps1 [nombres]. Sus ventanas no salen en el tuyo, y ni el ratón ni el teclado ni el fondo
# se mueven. Todo va con prioridad baja y, al acabar (o si cierras esta ventana), Windows cierra lo que quede abierto.
param([string[]]$Pruebas = @('probar', 'raton', 'buscador', 'selector', 'ajustes', 'convertir', 'actualizar', 'firma'), [string]$Exe = "dist\LightWallpapers.exe", [int]$Minutos = 15)
$ErrorActionPreference = 'Stop'
Add-Type @'
using System; using System.ComponentModel; using System.Runtime.InteropServices; using System.Text;
public static class Aparte {
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct SI { public int cb; public string r, desk, title; public int x, y, cx, cy, ax, ay, fill, flags; public short show, n; public IntPtr r2, hin, hout, herr; }
  [StructLayout(LayoutKind.Sequential)] struct PI { public IntPtr p, t; public int pid, tid; }
  [StructLayout(LayoutKind.Sequential)] struct LIM { public long a, b; public uint flags; public UIntPtr min, max; public uint act; public UIntPtr aff; public uint prio, sched; public ulong i0, i1, i2, i3, i4, i5; public UIntPtr m0, m1, m2, m3; }
  [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateDesktopW(string n, IntPtr d, IntPtr m, uint f, uint acc, IntPtr sa);
  [DllImport("user32.dll")] static extern bool CloseDesktop(IntPtr d);
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateProcessW(string app, StringBuilder cmd, IntPtr a, IntPtr b, bool inh, uint f, IntPtr env, string dir, ref SI s, out PI p);
  [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr CreateJobObjectW(IntPtr a, IntPtr n);
  [DllImport("kernel32.dll", SetLastError = true)] static extern bool SetInformationJobObject(IntPtr j, int c, ref LIM l, int n);
  [DllImport("kernel32.dll", SetLastError = true)] static extern bool AssignProcessToJobObject(IntPtr j, IntPtr p);
  [DllImport("kernel32.dll")] static extern bool TerminateJobObject(IntPtr j, uint c);
  [DllImport("kernel32.dll")] static extern uint ResumeThread(IntPtr t);
  [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
  [DllImport("kernel32.dll")] static extern bool GetExitCodeProcess(IntPtr h, out int c);
  [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
  [DllImport("kernel32.dll")] static extern IntPtr GetStdHandle(int n);
  [DllImport("kernel32.dll")] static extern bool SetHandleInformation(IntPtr h, uint m, uint f);
  static void Ok(bool b) { if (!b) throw new Win32Exception(Marshal.GetLastWin32Error()); }
  public static int Lanzar(string orden, string carpeta, uint ms) {
    const string nombre = "LightWallpapersPruebas"; IntPtr d = CreateDesktopW(nombre, IntPtr.Zero, IntPtr.Zero, 0, 0x10000000, IntPtr.Zero); Ok(d != IntPtr.Zero);
    IntPtr j = CreateJobObjectW(IntPtr.Zero, IntPtr.Zero); Ok(j != IntPtr.Zero);
    try {
      var l = new LIM { flags = 0x2000 | 0x20, prio = 0x4000 }; Ok(SetInformationJobObject(j, 9, ref l, Marshal.SizeOf<LIM>()));      // al soltarlo se cierra todo; prioridad por debajo de lo normal
      var s = new SI { desk = "winsta0\\" + nombre, flags = 0x100, hin = GetStdHandle(-10), hout = GetStdHandle(-11), herr = GetStdHandle(-12) }; s.cb = Marshal.SizeOf<SI>(); SetHandleInformation(s.hout, 1, 1); SetHandleInformation(s.herr, 1, 1);
      PI p; Ok(CreateProcessW(null, new StringBuilder(orden), IntPtr.Zero, IntPtr.Zero, true, 4, IntPtr.Zero, carpeta, ref s, out p));
      try { Ok(AssignProcessToJobObject(j, p.p)); ResumeThread(p.t); if (WaitForSingleObject(p.p, ms) != 0) { TerminateJobObject(j, 1); return 258; } int c; GetExitCodeProcess(p.p, out c); return c; } finally { CloseHandle(p.t); CloseHandle(p.p); }
    } finally { CloseHandle(j); CloseDesktop(d); }
  }
}
'@
$raiz = Split-Path $PSScriptRoot; $pwsh = (Get-Process -Id $PID).Path; $mal = @(); $env:FONDO_APARTE = '1'
foreach ($n in $Pruebas) {
  if ($n -notmatch '^[a-z]+$' -or !(Test-Path "$PSScriptRoot\$n.ps1")) { throw "No hay ninguna prueba «$n»." }
  $t = [Diagnostics.Stopwatch]::StartNew(); Write-Host "`n== $n"; $c = [Aparte]::Lanzar("`"$pwsh`" -NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\$n.ps1`" -Exe `"$Exe`"", $raiz, $Minutos * 60000)
  Write-Host "== $n`: $(if ($c) { $mal += $n; "FALLO ($c)" } else { 'bien' }), $([int]$t.Elapsed.TotalSeconds) s"
}
$env:FONDO_APARTE = $null; if ($mal) { Write-Host "`nFallan: $($mal -join ', ')"; exit 1 }; Write-Host "`nTodas bien."

// [Doruk-Aksoy] Holds a process still and lets it go on, for tests of a server that hangs without having died.
import { execFileSync } from "node:child_process";

// [Doruk-Aksoy] The command that suspends or resumes pid on this platform, Windows having no signal for it.
export function suspendCommand(pid, on, platform = process.platform) {
  if (!Number.isInteger(pid) || pid <= 0) throw new Error(`not a process id: ${pid}`);
  if (platform !== "win32") return { exe: "kill", args: [on ? "-STOP" : "-CONT", String(pid)] };
  const call = on ? "NtSuspendProcess" : "NtResumeProcess";
  // [Doruk-Aksoy] A LIB naming a folder that is gone, as an old Visual Studio leaves, fails Add-Type.
  const script = `$env:LIB = ''; $p = Get-Process -Id ${pid} -ErrorAction Stop; $t = Add-Type -PassThru -Name Fua${call} -MemberDefinition '[System.Runtime.InteropServices.DllImport("ntdll.dll")] public static extern int ${call}(System.IntPtr h);'; exit $t::${call}($p.Handle)`;
  return { exe: "powershell", args: ["-NoProfile", "-NonInteractive", "-Command", script] };
}

export function setSuspended(pid, on, { run = execFileSync, platform = process.platform } = {}) {
  const { exe, args } = suspendCommand(pid, on, platform);
  run(exe, args, { stdio: "pipe", windowsHide: true });
}

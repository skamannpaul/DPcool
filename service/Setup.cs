using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Security.Principal;
using System.ServiceProcess;
using Microsoft.Win32;

namespace DPcool {
    internal static class Setup {
        static readonly string root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "DPcool", "Monitor");
        static readonly string exe = Path.Combine(root,"DPcoolService.exe");
        static readonly string[] files = {
            "DPcoolService.exe","DPcoolService.exe.config","DPcoolRuntime.dll","Qt6Core.dll","Qt6Gui.dll",
            @"platforms\qoffscreen.dll","LibreHardwareMonitorLib.dll","BlackSharp.Core.dll","DiskInfoToolkit.dll",
            "RAMSPDToolkit-NDD.dll","HidSharp.dll","System.Memory.dll","System.Buffers.dll","System.Numerics.Vectors.dll",
            "System.Runtime.CompilerServices.Unsafe.dll","System.Threading.AccessControl.dll",
            "System.Security.Principal.Windows.dll","System.Security.AccessControl.dll"
        };
        static void Sc(string arguments) {
            var options = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory, "sc.exe"), arguments) {
                UseShellExecute=false, CreateNoWindow=true, RedirectStandardOutput=true
            };
            using (var p = Process.Start(options)) {
                string detail = p.StandardOutput.ReadToEnd();
                p.WaitForExit();
                if (p.ExitCode != 0) throw new InvalidOperationException(detail);
            }
        }
        static void SetRunning(bool enabled) {
            using (var sc = new ServiceController(Program.ServiceName)) {
                var desired = enabled ? ServiceControllerStatus.Running : ServiceControllerStatus.Stopped;
                if (sc.Status == desired) return;
                if (enabled) sc.Start(); else sc.Stop();
                sc.WaitForStatus(desired,TimeSpan.FromSeconds(18));
            }
        }
        static void CheckDirectory(string dir) {
            Directory.CreateDirectory(dir);
            if ((File.GetAttributes(dir) & FileAttributes.ReparsePoint) != 0)
                throw new IOException("安装目录不允许使用链接");
        }
        internal static int Manage(string[] args) {
            var current = WindowsIdentity.GetCurrent();
            string action = args[1];
            if (!(new []{"install","start","stop","remove","auto","manual"}).Contains(action)) return 2;
            var owner = args.Length == 3 ? new SecurityIdentifier(args[2]) : current.User;
            if (!new WindowsPrincipal(current).IsInRole(WindowsBuiltInRole.Administrator)) {
                var run = new ProcessStartInfo(typeof(Setup).Assembly.Location, "--manage " + action + " " + current.User.Value) {
                    UseShellExecute = true, Verb = "runas", WindowStyle = ProcessWindowStyle.Hidden
                };
                using (var p = Process.Start(run)) { p.WaitForExit(); return p.ExitCode; }
            }
            const string name = Program.ServiceName;
            string command = "\"" + exe + "\" --service";
            var previous = Registry.GetValue(@"HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\" + name, "ImagePath", null) as string;
            if (previous != null && !previous.Equals(command,StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("同名服务使用了其他程序，未作更改。");
            if (action != "install" && previous == null) return 3;
            switch (action) {
                case "install":
                    CheckDirectory(Path.GetDirectoryName(root));
                    CheckDirectory(root);
                    CheckDirectory(Path.Combine(root,"platforms"));
                    foreach (var f in files)
                        if (!File.Exists(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,f)))
                            throw new FileNotFoundException("安装文件不完整", f);
                    if (previous != null) SetRunning(false);
                    foreach (var f in files)
                        File.Copy(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,f),Path.Combine(root,f),true);
                    File.WriteAllText(Path.Combine(root,"owner.sid"),owner.Value);
                    if (previous == null)
                        Sc("create " + name + " binPath= \"\\\"" + exe + "\\\" --service\" start= auto DisplayName= \"DPcool Hardware Monitor\"");
                    Sc("description " + name + " \"DPcool hardware telemetry and LM-Series display refresh\"");
                    Sc("failure " + name + " reset= 86400 actions= restart/5000/restart/15000/restart/60000");
                    SetRunning(true);
                    break;
                case "stop": SetRunning(false); break;
                case "start": SetRunning(true); break;
                case "auto": case "manual": Sc("config " + name + " start= " + (action=="auto" ? "auto" : "demand")); break;
                case "remove":
                    SetRunning(false);
                    Sc("delete " + name);
                    // Retain the last display profile and only remove package-owned files.
                    foreach (var f in files) File.Delete(Path.Combine(root,f));
                    File.Delete(Path.Combine(root,"owner.sid"));
                    break;
            }
            return 0;
        }
    }
}

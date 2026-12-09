using System;
using System.IO;
using System.Text;
using System.Threading;
using System.Reflection;
using System.Diagnostics;
using System.Security.Principal;
using System.ServiceProcess;
[assembly: AssemblyTitle("DPcool background monitor")]
[assembly: AssemblyVersion("0.5.1.0")]
[assembly: AssemblyFileVersion("0.5.1.0")]
namespace DPcool {
    internal static class Program {
        internal const string ServiceName = "DPcoolMonitor";
        internal const string PipeName = "DPcool.Monitor.1";
        static int Main(string[] args) {
            try {
                Directory.SetCurrentDirectory(AppDomain.CurrentDomain.BaseDirectory);
                if (args.Length == 1 && args[0] == "--diagnose") {
                    Console.OutputEncoding = new UTF8Encoding(false);
                    using (var sensors = new Hardware()) {
                        sensors.Read(false);
                        Thread.Sleep(1300);
                        Console.WriteLine(sensors.Read(true));
                    }
                    return 0;
                }
                if (args.Length == 1 && args[0] == "--service") {
                    ServiceBase.Run(new MonitorService());
                    return 0;
                }
                if (args.Length >= 2 && args[0] == "--manage")
                    return Setup.Manage(args);
                if (args.Length == 3 && args[0] == "--simulate" && args[1].StartsWith("DPcool.Test.")) {
                    var sim = new Host(args[1], args[2], 2, WindowsIdentity.GetCurrent().User);
                    if (Console.IsInputRedirected) {
                        new Thread(() => { Console.ReadLine(); sim.Stop(); }) {IsBackground=true}.Start();
                    }
                    sim.Run();
                    return 0;
                }
                if (args.Length == 3 && (args[0] == "--portable" || args[0] == "--readonly") &&
                    args[1].StartsWith("DPcool.User.") && int.TryParse(args[2], out int pid)) {
                    var folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "DPcool", "DPcool");
                    bool probe = args[0] == "--readonly";
                    if (!probe) Directory.CreateDirectory(folder);
                    using (var parent = Process.GetProcessById(pid)) {
                        var host = new Host(args[1], probe ? "" : Path.Combine(folder, "portable.json"), probe ? 1 : 0,
                            WindowsIdentity.GetCurrent().User);
                        if (Console.IsInputRedirected) {
                            new Thread(() => { Console.ReadLine(); host.Stop(); }) {IsBackground=true}.Start();
                        }
                        host.Run(parent);
                    }
                    return 0;
                }
                return 2;
            } catch (Exception ex) { Console.Error.WriteLine(ex.ToString()); return 1; }
        }
    }
}

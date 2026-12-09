using System;
using System.Collections.Generic;
using System.Management;
using System.Security.Principal;
using System.Web.Script.Serialization;
using LibreHardwareMonitor.Hardware;

namespace DPcool {
    // Only sensor reads. No fan controllers, HID devices or vendor services are opened.
    internal sealed class Hardware : IDisposable {
        private readonly Computer computer = new Computer {
            IsCpuEnabled = true, IsMotherboardEnabled = true, IsStorageEnabled = true
        };
        private readonly List<string> errors = new List<string>();
        private readonly bool privileged = new WindowsPrincipal(WindowsIdentity.GetCurrent())
            .IsInRole(WindowsBuiltInRole.Administrator);
        private double ramRate;
        private int steps;
        private string fault = "";
        private bool open;
        public bool RetryNeeded { get; private set; }

        public Hardware() {
            try {
                computer.Open();
                open = true;
            } catch (Exception ex) { fault = ex.GetBaseException().Message; }
            try {
                using (var query = new ManagementObjectSearcher("SELECT ConfiguredClockSpeed FROM Win32_PhysicalMemory"))
                using (var result = query.Get()) {
                    foreach (ManagementObject dimm in result) {
                        using (dimm) {
                            var rate = Convert.ToDouble(dimm["ConfiguredClockSpeed"]);
                            if (rate > 0 && rate < 50000) ramRate = rate;
                        }
                    }
                }
            } catch (Exception) { /* optional SMBIOS value */ }
        }

        public void Dispose() { try { computer.Close(); } catch (Exception) { } }

        public string Read(bool diagnostic) {
            var values = new Dictionary<string, double>();
            var fans = new List<object>();
            var raw = new List<object>();
            errors.Clear();
            if (ramRate > 0) values["ram.clock"] = ramRate;
            if (open) {
                foreach (IHardware h in computer.Hardware) Visit(h, values, fans, diagnostic ? raw : null);
            }
            steps++;
            RetryNeeded = !open || (privileged && !values.ContainsKey("cpu.temp") && !values.ContainsKey("cpu.power"));
            string info = fault;
            if (!privileged && info == "" && !values.ContainsKey("cpu.temp")) info = "当前权限有限，安装后台服务可读取更多传感器";
            else if (info == "" && !values.ContainsKey("cpu.temp")) info = "CPU 温度不可用，请检查 PawnIO 驱动和权限";
            if (info == "" && errors.Count > 0) info = errors[0];
            return new JavaScriptSerializer().Serialize(new {
                values, fans, info, privileged, errors = diagnostic ? errors : null, raw = diagnostic ? raw : null
            });
        }

        private void Visit(IHardware h, Dictionary<string, double> values, List<object> fans, List<object> raw) {
            try {
                if (h.HardwareType != HardwareType.Storage || steps % 15 == 0) h.Update();
                foreach (ISensor s in h.Sensors) {
                    if (!s.Value.HasValue) continue;
                    double value = s.Value.Value;
                    if (double.IsNaN(value) || double.IsInfinity(value) || value < 0) continue;
                    string label = s.Name.Trim();
                    string id = s.Identifier.ToString();
                    string norm = label.ToUpperInvariant().Replace(" ", "").Replace("_", "").Replace("#", "");
                    if (raw != null && (s.SensorType == SensorType.Clock || (h.HardwareType == HardwareType.Storage && s.SensorType == SensorType.Temperature) ||
                        (label.Contains("Package") && h.HardwareType == HardwareType.Cpu)))
                        raw.Add(new { name = label, id, value, type = s.SensorType.ToString() });
                    if (h.HardwareType == HardwareType.Cpu) {
                        if (s.SensorType == SensorType.Temperature && label == "CPU Package" && value <= 130)
                            values["cpu.temp"] = value;
                        if (s.SensorType == SensorType.Power && label == "CPU Package" && value < 2000)
                            values["cpu.power"] = value;
                        if (s.SensorType == SensorType.Clock && (norm.StartsWith("CPUCORE") || norm.StartsWith("P-CORE") || norm.StartsWith("E-CORE"))
                            && !label.Contains("Effective") && value > 0 && value <= 12000)
                            Max(values, "cpu.clock", value);
                    } else if (h.HardwareType == HardwareType.Storage) {
                        if (s.SensorType == SensorType.Temperature && value > 0 && value < 130 &&
                            (norm == "COMPOSITETEMPERATURE" || norm == "TEMPERATURE" || norm == "DRIVETEMPERATURE"))
                            Max(values, "disk.temp", value);
                    } else if (s.SensorType == SensorType.Fan && value <= 50000) {
                        fans.Add(new { id, name = label, rpm = value });
                        if (norm.Contains("PUMP") && !values.ContainsKey("fan.pump")) values["fan.pump"] = value;
                        if (norm.StartsWith("CPUFAN") && !values.ContainsKey("fan.cpu")) values["fan.cpu"] = value;
                    } else if (s.SensorType == SensorType.Voltage) {
                        if ((norm == "+12V" || norm == "12V") && value <= 20) values["board.v12"] = value;
                        if ((norm == "+5V" || norm == "5V") && value <= 9) values["board.v5"] = value;
                    }
                }
            } catch (Exception ex) { errors.Add(h.HardwareType + ": " + ex.GetBaseException().Message); }
            foreach (IHardware child in h.SubHardware) Visit(child, values, fans, raw);
        }
        private static void Max(Dictionary<string, double> values, string key, double value) {
            double old;
            if (!values.TryGetValue(key, out old) || old < value) values[key] = value;
        }
    }
}

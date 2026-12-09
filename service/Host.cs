using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Pipes;
using System.Runtime.InteropServices;
using System.Security.AccessControl;
using System.Security.Principal;
using System.ServiceProcess;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;

namespace DPcool {
    // The pipe accepts bounded JSON requests. Only this process can submit sensor samples.
    internal sealed class Host {
        const int MaxRequest = 2 * 1024 * 1024;
        readonly byte[] buffer = new byte[MaxRequest * 2];
        readonly ManualResetEvent stop = new ManualResetEvent(false);
        readonly AutoResetEvent rescan = new AutoResetEvent(false);
        readonly BlockingCollection<Request> pending = new BlockingCollection<Request>(8);
        readonly Stopwatch clock = Stopwatch.StartNew();
        readonly JavaScriptSerializer serializer = new JavaScriptSerializer();
        readonly string pipeName, file;
        readonly int mode;
        readonly bool isService;
        bool finishLocal;
        readonly SecurityIdentifier owner;
        volatile int rate = 1000;
        volatile bool readHardware;

        volatile Data sample = new Data("{\"info\":\"正在初始化硬件传感器\"}", 0);
        sealed class Data {
            public readonly string Json;
            public readonly long Stamp;
            public Data(string json, long stamp) { Json = json; Stamp = stamp; }
        }
        sealed class Request {
            public byte[] input, result;
            public readonly ManualResetEventSlim ready = new ManualResetEventSlim();
            public volatile bool canceled;
        }
        [DllImport("DPcoolRuntime.dll", CallingConvention=CallingConvention.Cdecl, CharSet=CharSet.Unicode, ExactSpelling=true)]
        static extern int dpStart(int mode, string path);
        [DllImport("DPcoolRuntime.dll", CallingConvention=CallingConvention.Cdecl)]
        static extern int dpExchange(byte[] input, int size, int tick, [Out] byte[] output, int capacity, out int action);
        [DllImport("DPcoolRuntime.dll", CallingConvention=CallingConvention.Cdecl)]
        static extern int dpClockDelay();
        [DllImport("DPcoolRuntime.dll", CallingConvention=CallingConvention.Cdecl)]
        static extern void dpStop();

        public Host(string pipe, string path, int runMode, SecurityIdentifier sid, bool service = false) {
            pipeName = pipe;
            file = path;
            mode = runMode;
            isService = service;
            owner = sid;
        }
        public void Stop() { stop.Set(); }
        public void Run(Process parent = null) {
            if (dpStart(mode, file) == 0) throw new InvalidOperationException("Native initialization failed");
            var listener = new Thread(Listen) {IsBackground = true, Name = "Local pipe"};
            var reader = new Thread(Collect) {IsBackground = true, Name = "Read-only telemetry"};
            listener.Start();
            bool readerStarted = false;
            long next = 0;
            try {
                while (!stop.WaitOne(0) && (parent == null || !parent.HasExited)) {
                    long now = clock.ElapsedMilliseconds;
                    if (now >= next) {
                        var hw = sample;
                        string json = mode == 2 ? "{}" : now - hw.Stamp <= Math.Max(4500, rate * 3) ? hw.Json :
                            "{\"info\":\"硬件采样超时，已清除过期读数\"}";
                        var reply = Exchange(Encoding.UTF8.GetBytes(json), true);
                        var prefs = serializer.Deserialize<Dictionary<string,int>>(Encoding.UTF8.GetString(reply));
                        rate = prefs["interval"];
                        bool desired = prefs["read"] != 0;
                        if (mode != 2 && readHardware != desired) {
                            readHardware = desired;
                            if (!desired) sample = new Data("{}", now);
                            if (!readerStarted) { reader.Start(); readerStarted = true; }
                            else rescan.Set();
                        }
                        next = clock.ElapsedMilliseconds + rate;
                    }
                    // The display clock follows local wall time even with a 2 s or 5 s sample period.
                    int clockDelay = dpClockDelay();
                    int wait = Math.Max(1, Math.Min(200, (int)(next - clock.ElapsedMilliseconds)));
                    if (clockDelay > 0) wait = Math.Min(wait, clockDelay);
                    Request req;
                    if (!pending.TryTake(out req, wait)) continue;
                    if (!req.canceled) req.result = Exchange(req.input, false);
                    req.ready.Set();
                    if (finishLocal) Stop();
                }
            } finally {
                stop.Set();
                listener.Join(1500);
                if (reader.IsAlive) reader.Join(2500);
                dpStop();
            }
        }
        byte[] Exchange(byte[] input, bool tick) {
            int length = dpExchange(input, input.Length, tick ? 1 : 0, buffer, buffer.Length, out int action);
            if (action == 1) rescan.Set();
            if (action == 2 && !isService) finishLocal = true;
            if (length < 0) return Encoding.UTF8.GetBytes("{\"error\":\"无效的后台请求\"}");
            byte[] data = new byte[length];
            Buffer.BlockCopy(buffer, 0, data, 0, length);
            return data;
        }
        void Collect() {
            var wait = new WaitHandle[] { stop, rescan };
            int backoff = 15000;
            while (!stop.WaitOne(0)) {
                if (!readHardware) { WaitHandle.WaitAny(wait); continue; }
                try {
                    long opened = clock.ElapsedMilliseconds;
                    using (var monitor = new Hardware()) {
                        do {
                            var json = monitor.Read(false);
                            if (readHardware) sample = new Data(json, clock.ElapsedMilliseconds);
                            if (!monitor.RetryNeeded) backoff = 15000;
                            else if (clock.ElapsedMilliseconds - opened > backoff) {
                                backoff = Math.Min(300000, backoff * 2);
                                break;
                            }
                        } while (WaitHandle.WaitAny(wait, rate) == WaitHandle.WaitTimeout);
                    }
                } catch (Exception ex) {
                    sample = new Data(new JavaScriptSerializer().Serialize(new {info = ex.GetBaseException().Message}), clock.ElapsedMilliseconds);
                    if (stop.WaitOne(10000)) return;
                }
            }
        }
        PipeSecurity Access() {
            var acl = new PipeSecurity();
            acl.SetAccessRuleProtection(true, false);
            acl.AddAccessRule(new PipeAccessRule(new SecurityIdentifier(WellKnownSidType.NetworkSid, null),
                PipeAccessRights.FullControl, AccessControlType.Deny));
            foreach (var sid in new [] {WindowsIdentity.GetCurrent().User, new SecurityIdentifier(WellKnownSidType.LocalSystemSid,null),
                new SecurityIdentifier(WellKnownSidType.BuiltinAdministratorsSid,null)})
                acl.AddAccessRule(new PipeAccessRule(sid,PipeAccessRights.FullControl,AccessControlType.Allow));
            acl.AddAccessRule(new PipeAccessRule(owner,PipeAccessRights.ReadWrite | PipeAccessRights.CreateNewInstance,AccessControlType.Allow));
            return acl;
        }
        void Listen() {
            try {
                using (var pipe = new NamedPipeServerStream(pipeName,PipeDirection.InOut,1,PipeTransmissionMode.Byte,
                    PipeOptions.Asynchronous,8192,65536,Access())) {
                    var wait = new WaitHandle[2];
                    wait[0] = stop;
                    while (!stop.WaitOne(0)) {
                        bool attached = false;
                        try {
                            var connect = pipe.BeginWaitForConnection(null,null);
                            wait[1] = connect.AsyncWaitHandle;
                            if (WaitHandle.WaitAny(wait) == 0) return;
                            pipe.EndWaitForConnection(connect);
                            attached = true;
                            int length = BitConverter.ToInt32(Read(pipe,4,2000),0);
                            if (length < 2 || length > MaxRequest) continue;
                            var req = new Request {input = Read(pipe,length,3000)};
                            if (!pending.TryAdd(req)) continue;
                            if (!req.ready.Wait(7000)) { req.canceled = true; continue; }
                            byte[] msg = new byte[req.result.Length + 4];
                            Buffer.BlockCopy(BitConverter.GetBytes(req.result.Length),0,msg,0,4);
                            Buffer.BlockCopy(req.result,0,msg,4,req.result.Length);
                            var sending = pipe.WriteAsync(msg,0,msg.Length);
                            if (!sending.Wait(2500)) continue;
                            // Closing a Windows pipe discards unread bytes. Wait for the client's acknowledgement.
                            Read(pipe,1,1300);
                        } catch (IOException) { }
                          catch (System.TimeoutException) { }
                          catch (AggregateException) { }
                        finally { if (attached) { try { pipe.Disconnect(); } catch (IOException) { } } }
                    }
                }
            } catch (Exception ex) {
                if (!stop.WaitOne(0)) {
                    Console.Error.WriteLine(ex.Message);
                    Environment.Exit(8);
                }
            }
        }
        static byte[] Read(Stream stream, int count, int timeout) {
            var data = new byte[count];
            var timer = Stopwatch.StartNew();
            for (int offset=0; offset<count;) {
                var task = stream.ReadAsync(data,offset,count-offset);
                if (!task.Wait(Math.Max(0,timeout-(int)timer.ElapsedMilliseconds))) throw new System.TimeoutException();
                int n=task.Result;
                if(n==0) throw new EndOfStreamException();
                offset+=n;
            }
            return data;
        }
    }
    internal sealed class MonitorService : ServiceBase {
        Host host;
        Thread worker;
        public MonitorService() {
            ServiceName = Program.ServiceName;
            CanShutdown = CanStop = true;
            AutoLog = false;
        }
        protected override void OnStart(string[] args) {
            var owner = new SecurityIdentifier(File.ReadAllText("owner.sid").Trim());
            host = new Host(Program.PipeName, Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "display.json"), 0, owner, true);
            worker = new Thread(() => {
                try { host.Run(); }
                catch (Exception ex) {
                    try { File.WriteAllText("last-error.txt", ex.GetBaseException().Message); } catch (IOException) { }
                    Environment.Exit(5);
                }
            }) { IsBackground = true };
            worker.Start();
        }
        protected override void OnStop() {
            if (host != null) host.Stop();
            if (worker != null) worker.Join(10000);
        }
        protected override void OnShutdown() { OnStop(); }
    }
}

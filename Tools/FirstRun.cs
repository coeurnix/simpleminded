// Windows .NET Framework launcher for the small distribution only.
using System;
using System.Diagnostics;
using System.IO;
using System.Net;
using System.Security.Cryptography;
using System.Threading.Tasks;
using System.Windows.Forms;

class FirstRun : Form
{
    const string FileName = "Qwen3.5-9B-abliterated-Q4_K_M.gguf";
    const string Url = "https://huggingface.co/Abiray/Qwen3.5-9B-abliterated-GGUF/resolve/b52ba3767bde3e4f905474d15038497abe8c8cf3/" + FileName;
    const string Digest = "BDEFBC456A4A49AC5E6D1DF40DE2D64626E9BB95AB2997E6B8DAEA687CEDF20F";
    const long ModelBytes = 5627044704;
    static readonly string Root = AppDomain.CurrentDomain.BaseDirectory;
    static readonly string Model = Path.Combine(Root, @"Simpleminded\TryllStorage\models\Abiray--Qwen3.5-9B-abliterated-GGUF", FileName);
    static readonly string Partial = Model + ".part";
    readonly ProgressBar bar = new ProgressBar { Left=20, Top=86, Width=440, Maximum=1000 };
    readonly Label status = new Label { Left=20, Top=20, Width=440, Height=62 };
    readonly Button start = new Button { Left=20, Top=128, Width=180, Height=32, Text="Download and play" };

    FirstRun()
    {
        Text = "Simpleminded  |  First run";
        StartPosition = FormStartPosition.CenterScreen;
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        ClientSize = new System.Drawing.Size(480,180);
        Font = new System.Drawing.Font("Segoe UI",10);
        status.Text = "Fud needs a one-time 5.63 GB download from Hugging Face.\nAfter setup he runs locally. Keep the game folder together.";
        Controls.AddRange(new Control[] { status, bar, start });
        AcceptButton = start;
        start.Click += async delegate {
            start.Enabled = false;
            status.Text = "Connecting to Hugging Face...";
            try {
                await Task.Run((Action)Install);
                Play();
                Close();
            } catch (Exception e) {
                status.Text = "Setup paused. Check your connection and free disk space.\n" + e.Message;
                start.Text = "Retry";
                start.Enabled = true;
            }
        };
    }

    void Progress(long n)
    {
        Invoke((Action)delegate {
            bar.Value = (int)(1000*n/ModelBytes);
            status.Text = n == ModelBytes ? "Checking the download..." :
                String.Format("Downloading Qwen 3.5    {0:F2} / 5.63 GB    {1:P0}\nClose to pause. Run Simpleminded again to resume.", n/1e9, (double)n/ModelBytes);
        });
    }

    void Install()
    {
        Directory.CreateDirectory(Path.GetDirectoryName(Model));
        using (var stream = new FileStream(Partial, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.Read)) {
            if (stream.Length > ModelBytes) stream.SetLength(0);
            if (stream.Length < ModelBytes) {
                var req = (HttpWebRequest)WebRequest.Create(Url);
                req.ReadWriteTimeout = req.Timeout = 60000;
                if (stream.Length > 0) req.AddRange(stream.Length);
                using (var response = (HttpWebResponse)req.GetResponse())
                using (var input = response.GetResponseStream()) {
                    if (response.StatusCode == HttpStatusCode.OK) stream.SetLength(0);
                    else if (response.StatusCode != HttpStatusCode.PartialContent ||
                             response.Headers["Content-Range"] != "bytes " + stream.Length + "-" + (ModelBytes-1) + "/" + ModelBytes)
                        throw new IOException("Unexpected download range.");
                    stream.Position = stream.Length;
                    byte[] data = new byte[262144];
                    long next = 0;
                    int count;
                    while ((count = input.Read(data, 0, data.Length)) > 0) {
                        if (stream.Position + count > ModelBytes) throw new IOException("Unexpected file size.");
                        stream.Write(data, 0, count);
                        if (stream.Position >= next) {
                            Progress(stream.Position);
                            next = stream.Position + 1048576;
                        }
                    }
                }
            }
            if (stream.Length != ModelBytes) throw new IOException("Download interrupted.");
            Progress(ModelBytes);
            stream.Position = 0;
            using (var sha = SHA256.Create()) {
                if (BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", "") != Digest) {
                    stream.SetLength(0);
                    throw new IOException("Checksum failed. Retry to download a fresh copy.");
                }
            }
        }
        if (File.Exists(Model)) File.Replace(Partial, Model, null);
        else File.Move(Partial, Model);
    }

    static void Play()
    {
        string line = Environment.CommandLine.TrimStart();
        int end = line.StartsWith("\"") ? line.IndexOf('"',1) + 1 : line.IndexOf(' ');
        Process.Start(new ProcessStartInfo(Path.Combine(Root,"SimplemindedStart.exe"), end > 0 ? line.Substring(end).TrimStart() : "")
                      { WorkingDirectory = Root, UseShellExecute = false });
    }

    [STAThread]
    static void Main()
    {
        ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
        Application.EnableVisualStyles();
        try {
            if (File.Exists(Model) && new FileInfo(Model).Length == ModelBytes) Play();
            else Application.Run(new FirstRun());
        } catch (Exception e) {
            MessageBox.Show("Extract the entire ZIP to a writable folder.\n" + e.Message, "Simpleminded");
        }
    }
}

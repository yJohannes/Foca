using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;

using Foca.Core;

namespace Foca.Core;

public static class Log
{
    private static readonly object _lock = new();

    private static readonly string LogDirectory = Paths.GetLogDirectory();

    private static readonly string LogFile = Paths.GetLogFile();

    public static void Trace(string message)
        => Write("trace", message);
    
    public static void Debug(string message)
        => Write("debug", message);

    public static void Info(string message)
        => Write("info", message);

    public static void Warning(string message)
        => Write("warn", message);

    public static void Error(string message, Exception? exception = null)
        => Write("error", exception == null
            ? message
            : $"{message}: {exception}");

    public static void Critical(string message, Exception? exception = null)
    => Write("[critical]", exception == null
        ? message
        : $"{message}: {exception}");

    private static void Write(string level, string message)
    {
        var line = $"[{DateTime.Now:yyyy-MM-dd HH\\:mm\\:ss.fff}] [GUI] [{level}] {message}";

        // See it immediately in Visual Studio's Output window
        System.Diagnostics.Debug.WriteLine(line);

        // Persist it to disk
        lock (_lock)
        {
            Directory.CreateDirectory(LogDirectory);
            File.AppendAllText(
                LogFile,
                line + Environment.NewLine);
        }
    }
}
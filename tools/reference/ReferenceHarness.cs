// Reference harness for the original game (FNA build). Added to BrainEngine by
// tools/reference/setup.sh in a separate worktree; the original repository is never modified.
//
// Environment (all optional; nothing changes unless SNAILS_REF=1):
//   SNAILS_REF=1              enable the harness
//   SNAILS_REF_SEED=n         seed for BrainGame.Rand (default 1)
//   SNAILS_REF_SHOTS=a,b,c    frames (1-based draw count) to save as PNG
//   SNAILS_REF_DIR=path       where screenshots go (default "reference-shots")
//   SNAILS_REF_EXIT_AFTER=n   exit after n frames
// With the harness on, every Update gets exactly 1/60 s, so frame n is the same game state on every
// run whatever the real speed; the window is not full screen.

using System;
using System.Collections.Generic;
using System.IO;
using Microsoft.Xna.Framework;
using Microsoft.Xna.Framework.Graphics;

namespace TwoBrainsGames.BrainEngine
{
    public static class ReferenceHarness
    {
        public static readonly bool Enabled;
        public static readonly int Seed = 1;
        public static readonly string ShotDir = "reference-shots";
        public static readonly int ExitAfter;
        static readonly HashSet<int> Shots = new HashSet<int>();
        static readonly TimeSpan Step = TimeSpan.FromTicks(TimeSpan.TicksPerSecond / 60);
        static int _updates;
        static int _frames;

        static ReferenceHarness()
        {
            Enabled = Environment.GetEnvironmentVariable("SNAILS_REF") == "1";
            if (!Enabled) return;
            int v;
            if (int.TryParse(Environment.GetEnvironmentVariable("SNAILS_REF_SEED"), out v)) Seed = v;
            if (int.TryParse(Environment.GetEnvironmentVariable("SNAILS_REF_EXIT_AFTER"), out v)) ExitAfter = v;
            string dir = Environment.GetEnvironmentVariable("SNAILS_REF_DIR");
            if (!string.IsNullOrEmpty(dir)) ShotDir = dir;
            string shots = Environment.GetEnvironmentVariable("SNAILS_REF_SHOTS");
            if (!string.IsNullOrEmpty(shots))
                foreach (string s in shots.Split(','))
                    if (int.TryParse(s.Trim(), out v)) Shots.Add(v);
            Console.WriteLine("ReferenceHarness: seed " + Seed + ", shots [" + shots + "], exit after " + ExitAfter);
        }

        // Replaces the GameTime passed to the engine: fixed 1/60 s steps.
        public static GameTime FixedTime(GameTime real)
        {
            if (!Enabled) return real;
            _updates++;
            return new GameTime(TimeSpan.FromTicks(Step.Ticks * _updates), Step);
        }

        // Called at the end of BrainGame.Draw.
        public static void AfterDraw(Game game, GraphicsDevice device)
        {
            if (!Enabled) return;
            _frames++;
            if (Shots.Contains(_frames))
            {
                int w = device.PresentationParameters.BackBufferWidth;
                int h = device.PresentationParameters.BackBufferHeight;
                Color[] data = new Color[w * h];
                device.GetBackBufferData(data);
                Directory.CreateDirectory(ShotDir);
                string path = Path.Combine(ShotDir, string.Format("frame-{0:D5}.png", _frames));
                using (Texture2D tex = new Texture2D(device, w, h))
                using (FileStream fs = File.Create(path))
                {
                    tex.SetData(data);
                    tex.SaveAsPng(fs, w, h);
                }
                Console.WriteLine("ReferenceHarness: saved " + path);
            }
            if (ExitAfter > 0 && _frames >= ExitAfter) game.Exit();
        }
    }
}

import os
import tkinter as tk
import subprocess
import threading
import json

# C++-programmet bygget med: cmake --build build  (ligger i pc/build/pc.exe)
HERE = os.path.dirname(os.path.abspath(__file__))
EXE = os.path.join(HERE, "build", "pc.exe" if os.name == "nt" else "pc")

MAP_W, MAP_H = 1200, 800

OUTER_WALL = [(50, 50), (1150, 50), (1150, 750), (50, 750), (50, 50)]

# Rød væg
RED_WALL = [(750, 100), (750, 600), (300, 600)]
RED_ROOM = (900, 250, 1150, 450)

INNER_WALLS = [
    [(900, 250), (1150, 250)],
    [(900, 450), (1150, 450)],
]

# Room: (x1, y1, x2, y2)
ROOMS = {
    "Sofa2": (50, 550, 250, 750),
    "Main": (900, 50, 1150, 250),
    "Sofa1": (900, 450, 1150, 650),
}

# Where the blue dot sits in each room
ROBOT_POS = {
    "Sofa2": (150, 650),
    "Main": (1025, 150),
    "Sofa1": (1025, 550),
}

# Command "4" = wait. This is how long the robot waits at the sofa (seconds).
# It must match the number in the "4" entries below.
WAIT_SECONDS = 60

# ---------------------------------------------------------------------------
# Robot commands. Each list is a full round trip:
#   Main -> sofa, wait 60 s ("4"), sofa -> Main.
# The robot always ends up back in Main.
# ---------------------------------------------------------------------------

main2sofa1 = [["1", "100"], ["2", "90"], ["1", "1150"], ["2", "90"], ["1", "100"], ["2", "180"],
              ["4", "60"],
              ["1", "100"], ["3", "90"], ["1", "1150"], ["3", "90"], ["1", "100"], ["3", "180"], ["9", "000"]]

main2sofa2 = [["1", "500"],  ["2", "180"], ["4", "60"], ["1", "500"], ["2", "180"], ["9", "000"]]

# Only trips that start in Main exist.
VECTORS = {
    "Sofa1": main2sofa1,
    "Sofa2": main2sofa2,
}


class RobotApp:
    def __init__(self, root):
        self.root = root
        root.title("Robot Floor Plan & Control")
        root.configure(background="white")

        screen_h = root.winfo_screenheight()
        screen_w = root.winfo_screenwidth()
        self.k = min(1.0, (screen_h - 220) / MAP_H, (screen_w - 40) / MAP_W)

        # VIGTIGT: knapperne pakkes FØR canvas, så de altid er synlige i bunden
        bar = tk.Frame(root, bg="white")
        bar.pack(side="bottom", pady=10)

        self.canvas = tk.Canvas(root, width=int(MAP_W * self.k), height=int(MAP_H * self.k),
                                bg="white", highlightthickness=0)
        self.canvas.pack(side="top")

        self.draw_map()

        x, y = ROBOT_POS["Main"]
        self.robot = self.canvas.create_oval(x - 12, y - 12, x + 12, y + 12,
                                             fill="blue", outline="black", width=2)

        # scales all on the canvas (map + robot) to the screen size
        self.canvas.scale("all", 0, 0, self.k, self.k)

        self.pos = [x * self.k, y * self.k]
        self.active = False     # True during a whole trip (there, wait, back)

        # pc.exe skal kunne finde PortAudio- og gcc-DLL'erne fra MSYS2
        env = os.environ.copy()
        if os.path.isdir(r"C:\msys64\ucrt64\bin"):
            env["PATH"] = r"C:\msys64\ucrt64\bin;" + env["PATH"]

        # Start C++-programmet
        try:
            self.proc = subprocess.Popen(
                [EXE],
                cwd=HERE,
                env=env,
                stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,
                text=True,
                encoding="utf-8",
                errors="replace",
            )
            threading.Thread(target=self.read_output, daemon=True).start()
        except Exception as e:
            print(f"Kunne ikke starte {EXE}: {e}")
            self.proc = None

        root.protocol("WM_DELETE_WINDOW", self.on_close)

        tk.Label(bar, text="Robot Commands:", bg="white",
                 font=("Arial", 11, "bold")).pack(side="left", padx=5)

        # No button for Main: the robot always returns there by itself.
        for name in VECTORS:
            tk.Button(bar, text=f"Go to {name}", width=15, height=2, bg="lightgray",
                      command=lambda n=name: self.go_to(n)).pack(side="left", padx=4)

        self.canvas.bind("<Button-1>", self.on_click)

    # ---------- tegning ----------
    def draw_map(self):
        c = self.canvas
        c.create_line(*sum(OUTER_WALL, ()), width=3, fill="black")

        for w in INNER_WALLS:
            c.create_line(*sum(w, ()), width=3, fill="black")

        c.create_line(*sum(RED_WALL, ()), width=4, fill="red")

        for name, (x1, y1, x2, y2) in ROOMS.items():
            c.create_rectangle(x1, y1, x2, y2, outline="green", width=2,
                               fill="#d7f5d7", stipple="gray25")
            c.create_text((x1 + x2) / 2, (y1 + y2) / 2 - 25, text=name,
                          fill="darkgreen", font=("Arial", 12, "bold"))

    def place_robot(self, room):
        x, y = ROBOT_POS[room]
        nx, ny = x * self.k, y * self.k
        self.canvas.move(self.robot, nx - self.pos[0], ny - self.pos[1])
        self.pos = [nx, ny]

    # ---------- interaction ----------
    def on_click(self, event):
        ex, ey = event.x / self.k, event.y / self.k
        for name, (x1, y1, x2, y2) in ROOMS.items():
            if x1 <= ex <= x2 and y1 <= ey <= y2:
                if name in VECTORS:   # clicking Main does nothing
                    self.go_to(name)
                return

    def go_to(self, target):
        # Ignore clicks while a trip is running
        if self.active or target not in VECTORS:
            return

        vectors = VECTORS[target]
        print(f"Main -> {target}, wait {WAIT_SECONDS} s, back to Main. Vectors: {vectors}")

        self.active = True
        self.send_to_robot(vectors)

        # Show the robot at the sofa, wait, then show it back in Main
        self.place_robot(target)
        self.root.after(WAIT_SECONDS * 1000, self.return_to_main)

    def return_to_main(self):
        self.place_robot("Main")
        print("Back in Main.")
        self.active = False

    def send_to_robot(self, vectors):
        if not self.proc or not vectors:
            return
        as_strings = [[str(a), str(b)] for a, b in vectors]
        try:
            self.proc.stdin.write(json.dumps(as_strings) + "\n")
            self.proc.stdin.flush()
        except Exception as e:
            print(f"Fejl ved afsendelse til pc.exe: {e}")

    def read_output(self):
        # Læser ALT hvad C++ skriver, så vi kan se det i terminalen,
        # og så pipen aldrig bliver fuld.
        for line in self.proc.stdout:
            print("[pc]", line.rstrip())
        print("[pc] programmet er stoppet")

    def on_close(self):
        # Luk pc.exe sammen med vinduet, ellers bliver det ved med at køre i baggrunden
        if self.proc:
            self.proc.terminate()
        self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    app = RobotApp(root)
    root.mainloop()
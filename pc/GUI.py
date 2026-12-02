import os
import tkinter as tk
import threading
import subprocess, json

# C++-programmet bygget med: cmake --build build  (ligger i pc/build/pc.exe)
here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.join(here, "build", "pc.exe" if os.name == "nt" else "pc")

# pc.exe skal kunne finde PortAudio- og gcc-DLL'erne fra MSYS2
env = os.environ.copy()
if os.path.isdir(r"C:\msys64\ucrt64\bin"):
    env["PATH"] = r"C:\msys64\ucrt64\bin;" + env["PATH"]

proc = subprocess.Popen(
    [exe],
    cwd=here,
    env=env,
    stdin=subprocess.PIPE,
    stdout=subprocess.PIPE,
    text=True,
    encoding="utf-8",
    errors="replace",
)

def read_output():
    # Læser ALT hvad C++ skriver, så vi kan se det i terminalen,
    # og så pipen aldrig bliver fuld.
    for line in proc.stdout:
        print("[pc]", line.rstrip())
    print("[pc] programmet er stoppet")


threading.Thread(target=read_output, daemon=True).start()


def send_to_robot(vectors):
    # Returnerer True hvis turen blev sendt.
    # Ingen ventetjek: vent selv til robotten er færdig, før du trykker igen.
    if not vectors:
        return False
    as_strings = [[str(a), str(b)] for a, b in vectors]
    proc.stdin.write(json.dumps(as_strings) + "\n")
    proc.stdin.flush()
    return True

root = tk.Tk()

root.title("Robot GUI")
root.configure(background="white")
root.minsize(500,500)
root.maxsize(1920,1080)
root.geometry("720x500+50+50")

tk.Label(root, text="Robot command window ",bg="white").pack()

bar = tk.Frame(root)               # container for the buttons
bar.pack(side="bottom",pady=10)                   # packed second = below the canvas

main2sofa1 = [["1","200"],["2","90"],["1","1100"],["2","90"],["1","200"],["2","180"],["9","000"]]
sofa12main = [["1","200"],["3","290"],["1","1100"],["3","90"],["1","200"],["3","180"],["9","000"]]

sofa12sofa2 = [["1","2000"],["2","180"],["9","000"]]
sofa22sofa1 = [["1","2000"],["2","180"],["9","000"]]

main2sofa2 = [["1","200"],["2","902"],["1","1100"],["3","90"],["1","1900"],["2","180"],["9","000"]]
sofa22main = [["1","1900"],["2","90"],["1","1100"],["3","90"],["1","200"],["2","180"],["9","000"]]

current_location = "Main"

def click_sofa1():
    global current_location
    if current_location == "Main":
        vectors = main2sofa1
        print(f"Moving from Main to Sofa1. Vectors: {vectors}")

    elif current_location == "Sofa2":
        vectors = sofa22sofa1
        print(f"Moving from Sofa2 to Sofa1. Vectors: {vectors}")

    else:
        print("Robot is already at Sofa1!")
        vectors = []

    if send_to_robot(vectors):
        current_location = "Sofa1"

def click_sofa2():
    global current_location
    if current_location == "Sofa1":
        vectors = sofa12sofa2
        print(f"Moving from Sofa1 to Sofa2. Vectors: {vectors}")

    elif current_location == "Main":
        vectors = main2sofa2
        print(f"Moving from main to Sofa2. Vectors: {vectors}")

    else:
        print("Robot is already at Sofa2!")
        vectors = []

    if send_to_robot(vectors):
        current_location = "Sofa2"


def click_main():   
    global current_location
    if current_location == "Sofa1":
            vectors = sofa12main
            print(f"Moving from Sofa1 to Main. Vectors: {vectors}")
    
    elif current_location == "Sofa2":
            vectors = sofa22main
            print(f"Moving from Sofa2 to Main. Vectors: {vectors}")
    
    else:
            print("Robot is already at Main!")
            vectors = []

    if send_to_robot(vectors):
        current_location = "Main"


button1 = tk.Button(bar,text="Sofa1",width="25",height="2",bg="gray", command=click_sofa1).pack(side="left",padx="5")
button2 = tk.Button(bar,text="Sofa2",width="25",height="2",bg="gray", command=click_sofa2).pack(side="left",padx="5")
button3 = tk.Button(bar, text="Main",width="25",height="2",bg="gray", command=click_main).pack(side="left",padx="5")

def on_close():
    # Luk pc.exe sammen med vinduet, ellers bliver det ved med at køre i baggrunden
    proc.terminate()
    root.destroy()


root.protocol("WM_DELETE_WINDOW", on_close)
root.mainloop()

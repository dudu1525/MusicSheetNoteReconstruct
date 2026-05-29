import json
import subprocess
import os
from music21 import stream, note

print("WORKING DIR:", os.getcwd())

class Note:
    def __init__(self, pitch, duration, x=0, y=0):
        self.pitch = pitch
        self.duration = duration
        self.x = x
        self.y = y
    def __repr__(self):
        return f"Note(pitch={self.pitch}, duration={self.duration}, x={self.x}, y={self.y})"    

pitch_map = {
    0: "C4", 1: "D4", 2: "E4", 3: "F4", 4: "G4", 5: "A4", 
    6: "B4", 7: "C5", 8: "D5", 9: "E5", 10: "F5", 11: "G5"
}

duration_map = {
    0: 4.0, # full
    1: 2.0, # half
    2: 1.0, # quarter
    3: 0.5  # eighth
}


def run_cpp_app(exe_path, image_path, output_json_path, show_ui=False):
    
    exe_path = os.path.abspath(exe_path)
    image_path = os.path.abspath(image_path)
    output_json_path = os.path.abspath(output_json_path)

    if not os.path.exists(image_path):
        print(f"Error: Could not find image at {image_path}")
        return False

    print(f"Running C++ app to process image: {image_path}...")
    
    command = [exe_path, image_path, output_json_path]
    if show_ui:
        command.append("--show")

    result = subprocess.run(command, capture_output=True, text=True)

    if result.returncode != 0:
        print(f"C++ App Failed! Error Code: {result.returncode}")
        print(f"C++ Output: {result.stderr}")
        return False
        
    print("C++ processing complete. JSON generated.")
    return True


def load_notes(filename):
    with open(filename, "r") as f:
        data = json.load(f)

    notes_vector = []
    for n in data:
        note_obj = Note(
            pitch=n["pitch"],
            duration=n["type"],
            x=n.get("x", 0),
            y=n.get("y", 0)
        )
        notes_vector.append(note_obj)

    return notes_vector


def to_midi(notes_vector, pitch_map, duration_map):
    s = stream.Stream()
    for n in notes_vector:
        m = note.Note(pitch_map[n.pitch])
        m.quarterLength = duration_map[n.duration]
        s.append(m)
    
    output_midi = 'output.mid'
    s.write('midi', fp=output_midi)
    print(f"Success! MIDI file saved as: {output_midi}")


def main():
    BASE_DIR = os.path.dirname(os.path.abspath(__file__))
    CPP_EXE = os.path.join(BASE_DIR, "CPP", "NoteReconstruct.exe")
    TARGET_IMAGE = os.path.join(BASE_DIR, "images", "JoyOde2.png")
    JSON_FILE = os.path.join(BASE_DIR, "notes.json")

    success = run_cpp_app(CPP_EXE, TARGET_IMAGE, JSON_FILE, show_ui=False)
    
    if not success:
        print("Pipeline stopped because C++ failed to generate the JSON.")
        return

    if not os.path.exists(JSON_FILE):
        print(f"Error: C++ finished but {JSON_FILE} was not created.")
        return

    notes = load_notes(JSON_FILE)
    
    print("\nExtracted Notes:")
    for n in notes:
        print(n)

    print("\nConverting to MIDI...")
    to_midi(notes, pitch_map, duration_map)

if __name__ == "__main__":
    main()
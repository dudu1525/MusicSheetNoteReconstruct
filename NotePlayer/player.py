import json
from music21 import stream, note
import os
print("WORKING DIR:", os.getcwd())

#make format for midi files, but first notes need to be converted
#input format from csv file:
# 0-full note 1-half note 2-quarter note 3-eighth note
# 0 -C4, 1-D4, 2-E4,3-F4,4-G4,5-A4,6-B4,7-C5,8-D5,9-E5,10-F5,11-G5
class Note:
    def __init__(self, pitch, duration, x=0, y=0):
        self.pitch = pitch
        self.duration = duration
        self.x = x
        self.y = y
    def __repr__(self):
        return f"Note(pitch={self.pitch}, duration={self.duration}, x={self.x}, y={self.y})"    
pitch_map = {
    0: "C4", 
    1: "D4",
    2: "E4",
    3: "F4",
    4: "G4",
    5: "A4",
    6: "B4",
    7: "C5",
    8: "D5",
    9: "E5",
    10: "F5",
    11: "G5"
}

duration_map = {
    0: 4.0, #full
    1: 2.0, #half
    2: 1.0, #quarter
    3: 0.5 #eighth
}

def load_notes(filename):
    with open(filename, "r") as f:
        data = json.load(f)

    notes_vector = []

    for n in data:
        note = Note(
            pitch=n["pitch"],
            duration=n["type"],
            x=n.get("x", 0),
            y=n.get("y", 0)
        )
        notes_vector.append(note)

    return notes_vector
def to_midi(notes_vector, pitch_map, duration_map):
    s = stream.Stream()
    for n in notes_vector:
        m = note.Note(pitch_map[n.pitch])
        m.quarterLength = duration_map[n.duration]
        s.append(m)
    s.write('midi', fp='output.mid')
def main():
    notes = load_notes("notes.json")

    for n in notes:
        print(n)

    to_midi(notes, pitch_map, duration_map)

if __name__ == "__main__":
    main()
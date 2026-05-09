import sys

def find_strings(filename, min_len=4):
    with open(filename, 'rb') as f:
        data = f.read()
    
    strings = []
    current = b""
    for b in data:
        if 32 <= b <= 126:
            current += bytes([b])
        else:
            if len(current) >= min_len:
                strings.append(current.decode('ascii', errors='ignore'))
            current = b""
    return strings

if __name__ == "__main__":
    filename = sys.argv[1]
    pattern = sys.argv[2] if len(sys.argv) > 2 else ""
    
    all_strings = find_strings(filename)
    for s in all_strings:
        if pattern.lower() in s.lower():
            print(s)

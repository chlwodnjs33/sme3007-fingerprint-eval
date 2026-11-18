"""Smoke test: call FpAlgo.dll through the KISA interface exactly like a test tool would."""
import ctypes, sys
dll = ctypes.CDLL(sys.argv[1])
P = ctypes.POINTER
for f in (dll.KISA_Enroll, dll.KISA_Attempt):
    f.argtypes = [ctypes.c_int, P(ctypes.c_ubyte), P(ctypes.c_ubyte), P(ctypes.c_int), P(ctypes.c_int), ctypes.c_char_p]
    f.restype = ctypes.c_int
dll.KISA_Compare.argtypes = [P(ctypes.c_ubyte), P(ctypes.c_ubyte), P(ctypes.c_double), P(ctypes.c_int), ctypes.c_char_p]
dll.KISA_Compare.restype = ctypes.c_int

def pixels(path):  # FVC TIFF: 512-byte header, then raw 8-bit pixels
    data = open(path, "rb").read()[512:]
    return (ctypes.c_ubyte * len(data)).from_buffer_copy(data)

def extract(fn, itype, path):
    buf, size, code, msg = (ctypes.c_ubyte * 1000000)(), ctypes.c_int(), ctypes.c_int(), ctypes.create_string_buffer(256)
    ret = fn(itype, pixels(path), buf, ctypes.byref(size), ctypes.byref(code), msg)
    return ret, buf, size.value, code.value, msg.value

for db, itype in [("FVC2000_DB3_B", 1), ("FVC2002_DB3_B", 2), ("FVC2004_DB1_B", 3)]:
    r1, e, n1, *_ = extract(dll.KISA_Enroll, itype, f"data/{db}/101_1.tif")
    r2, g, n2, *_ = extract(dll.KISA_Attempt, itype, f"data/{db}/101_2.tif")
    r3, i, n3, *_ = extract(dll.KISA_Attempt, itype, f"data/{db}/102_1.tif")
    s, code, msg = ctypes.c_double(), ctypes.c_int(), ctypes.create_string_buffer(256)
    dll.KISA_Compare(e, g, ctypes.byref(s), ctypes.byref(code), msg); gen = s.value
    dll.KISA_Compare(e, i, ctypes.byref(s), ctypes.byref(code), msg); imp = s.value
    print(f"{db}: ret={r1}{r2}{r3} tpl={n1}/{n2}B genuine={gen:.3f} impostor={imp:.3f}")
r, *_, code, msg = extract(dll.KISA_Enroll, 42, "data/FVC2000_DB3_B/101_1.tif")
print("bad iType ->", r, code, msg.decode())

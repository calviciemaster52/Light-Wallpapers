# Firma una versión: firmar.py <zip> <versión> <firma.cpp>. Deja <zip>.firma al lado. Lo usa la publicación (compilar.yml).
# La clave privada llega en la variable CLAVE_FIRMA (D, X e Y: 192 cifras) y no se escribe en ningún registro. Solo necesita openssl.
import base64, hashlib, os, re, subprocess, sys, tempfile

def der(d, x, y):  # la clave en el formato que entiende openssl (SEC1, P-256)
    return bytes.fromhex("30770201010420" + d + "a00a06082a8648ce3d030107a14403420004" + x + y)

def raw(sig):  # de DER a r y s, de 32 bytes cada uno
    at, out = 2, b""
    for _ in range(2):
        n = sig[at + 1]; v = sig[at + 2:at + 2 + n].lstrip(b"\0"); out += v.rjust(32, b"\0"); at += 2 + n
    return out

zip_, version, source = sys.argv[1:4]
public = re.search(r'kSigner\[\] = "([0-9a-fA-F]*)"', open(source, encoding="utf-8").read()).group(1).lower()
key = re.sub(r"\s", "", os.environ.pop("CLAVE_FIRMA", "")).lower()
if not public and not key:
    print("::notice::Todavía no hay clave de firma: se publica sin firmar."); sys.exit(0)
if not re.fullmatch(r"[0-9a-f]{192}", key):
    sys.exit("::error::Falta el secreto CLAVE_FIRMA, o no es el que da crear-clave.cmd. No se publica.")
if key[64:] != public:
    sys.exit("::error::La clave privada no es la pareja de la clave pública de firma.cpp. No se publica.")
sha = hashlib.sha256(open(zip_, "rb").read()).hexdigest()
with tempfile.TemporaryDirectory() as t:
    k, m, s = (os.path.join(t, n) for n in "kms")
    with os.fdopen(os.open(k, os.O_WRONLY | os.O_CREAT, 0o600), "w") as f:
        f.write("-----BEGIN EC PRIVATE KEY-----\n" + base64.encodebytes(der(key[:64], key[64:128], key[128:])).decode() + "-----END EC PRIVATE KEY-----\n")
    with open(m, "wb") as f: f.write(f"Light Wallpapers\n{version}\n{sha}\n".encode())
    subprocess.run(["openssl", "dgst", "-sha256", "-sign", k, "-out", s, m], check=True, capture_output=True)
    subprocess.run(["openssl", "dgst", "-sha256", "-prverify", k, "-signature", s, m], check=True, capture_output=True)
    sign = raw(open(s, "rb").read()).hex()
with open(zip_ + ".firma", "w", newline="\n") as f: f.write(sign + "\n")
print(f"Firmada la versión {version}.")

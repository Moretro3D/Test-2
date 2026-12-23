"""Verifie que le firmware accepte chaque fichier que l'installateur lui envoie.

Les regles validXxxName de sdmon.cpp sont compilees telles quelles puis
appliquees a tous les noms du pack (web/sprites.pak s'il existe) et, dans tous
les cas, aux visuels attendus des trois regions."""
import re
import struct
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
names = {f"backgrounds/arena_{r}_{k}{i}.art" for r in ("kanto", "johto", "hoenn")
         for k in ("", "leader_", "badge32_", "badge64_") for i in range(8)}
pak = root / "web/sprites.pak"
if pak.exists():
    with pak.open("rb") as f:
        assert f.read(4) == b"TPAK"
        for _ in range(struct.unpack("<H", f.read(2))[0]):
            names.add(f.read(f.read(1)[0]).decode())
            f.read(4)
source = (root / "sdmon.cpp").read_text(encoding="utf-8")
rules = "".join(re.search(rf"static bool {n}\(.*?\n}}\n", source, re.S).group(0)
                for n in ("validMonName", "validBackgroundName", "validMusicName"))
shim = r'''
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <string>
struct String : std::string {
  using std::string::string; String(const std::string &s) : std::string(s) {}
  bool startsWith(const char *p) const { return rfind(p, 0) == 0; }
  bool endsWith(const char *p) const { std::string s(p); return size() >= s.size() && compare(size() - s.size(), s.size(), s) == 0; }
  String substring(int a, int b) const { return String(substr(a, b - a)); }
  int toInt() const { return atoi(c_str()); }
};
static bool isDigit(char c) { return isdigit((unsigned char)c); }
''' + rules + r'''
int main() {
  std::string line; int bad = 0;
  while (std::getline(std::cin, line)) {
    auto cut = line.find('/'); std::string dir = line.substr(0, cut); String name(line.substr(cut + 1));
    bool ok = dir == "mons" ? validMonName(name) : dir == "backgrounds" ? validBackgroundName(name) : dir == "music" && validMusicName(name);
    if (!ok) { std::cout << "REFUSE PAR LE FIRMWARE : " << line << "\n"; bad++; }
  }
  return bad != 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    (Path(tmp) / "a.cpp").write_text(shim, encoding="utf-8")
    subprocess.run(["g++", "-std=c++17", "-w", f"{tmp}/a.cpp", "-o", f"{tmp}/a"], check=True)
    done = subprocess.run([f"{tmp}/a"], input="\n".join(sorted(names)), text=True, capture_output=True)
if done.returncode:
    raise SystemExit(done.stdout or "echec du controle")
print(f"AUDIT INSTALLATION SD OK : {len(names)} fichiers acceptes par le firmware")

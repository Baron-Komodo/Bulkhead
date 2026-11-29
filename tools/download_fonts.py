import os
import urllib.request
import ssl

ctx = ssl.create_default_context()
ctx.check_hostname = False
ctx.verify_mode = ssl.CERT_NONE

# Haze Gray Eurostile family and open-source OFL counterparts
FONTS = {
    # Michroma: Direct OFL geometric squircle homage to Eurostile (Display, Bold)
    "Michroma-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/michroma/Michroma-Regular.ttf",
    
    # Orbitron: Geometric sci-fi/tactical squircle typeface with multiple weights
    "Orbitron-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/orbitron/static/Orbitron-Regular.ttf",
    "Orbitron-Medium.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/orbitron/static/Orbitron-Medium.ttf",
    "Orbitron-Bold.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/orbitron/static/Orbitron-Bold.ttf",
    "Orbitron-Black.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/orbitron/static/Orbitron-Black.ttf",
    
    # Numeric / Condensed: Barlow Semi Condensed & Condensed
    "BarlowSemiCondensed-SemiBold.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/barlowsemicondensed/BarlowSemiCondensed-SemiBold.ttf",
    "BarlowSemiCondensed-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/barlowsemicondensed/BarlowSemiCondensed-Regular.ttf",
    "BarlowCondensed-SemiBold.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/barlowcondensed/BarlowCondensed-SemiBold.ttf",
    "BarlowCondensed-Bold.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/barlowcondensed/BarlowCondensed-Bold.ttf",
    "BarlowCondensed-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/barlowcondensed/BarlowCondensed-Regular.ttf",
    
    # Mono: JetBrains Mono
    "JetBrainsMono.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/jetbrainsmono/static/JetBrainsMono-Regular.ttf",
}

LICENSES = {
    "Michroma_OFL.txt": "https://raw.githubusercontent.com/google/fonts/main/ofl/michroma/OFL.txt",
    "Orbitron_OFL.txt": "https://raw.githubusercontent.com/google/fonts/main/ofl/orbitron/OFL.txt",
    "BarlowCondensed_OFL.txt": "https://raw.githubusercontent.com/google/fonts/main/ofl/barlowcondensed/OFL.txt",
    "JetBrainsMono_OFL.txt": "https://raw.githubusercontent.com/google/fonts/main/ofl/jetbrainsmono/OFL.txt",
}

def main():
    target_dir = os.path.join("data", "fonts")
    license_dir = os.path.join(target_dir, "LICENSES")
    os.makedirs(target_dir, exist_ok=True)
    os.makedirs(license_dir, exist_ok=True)
    
    headers = {"User-Agent": "Mozilla/5.0"}
    
    for filename, url in FONTS.items():
        dest = os.path.join(target_dir, filename)
        print(f"Downloading {filename}...")
        try:
            req = urllib.request.Request(url, headers=headers)
            with urllib.request.urlopen(req, context=ctx, timeout=15) as resp:
                data = resp.read()
                if len(data) > 1000:
                    with open(dest, "wb") as f:
                        f.write(data)
                    print(f"  OK ({len(data)} bytes)")
                else:
                    print(f"  FAILED: response too small ({len(data)} bytes)")
        except Exception as e:
            print(f"  ERROR: {e}")

    for filename, url in LICENSES.items():
        dest = os.path.join(license_dir, filename)
        print(f"Downloading license {filename}...")
        try:
            req = urllib.request.Request(url, headers=headers)
            with urllib.request.urlopen(req, context=ctx, timeout=15) as resp:
                data = resp.read()
                with open(dest, "wb") as f:
                    f.write(data)
                print(f"  OK ({len(data)} bytes)")
        except Exception as e:
            print(f"  ERROR: {e}")

if __name__ == "__main__":
    main()

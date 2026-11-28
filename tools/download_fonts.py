import os
import urllib.request
import ssl

ctx = ssl.create_default_context()
ctx.check_hostname = False
ctx.verify_mode = ssl.CERT_NONE

FONTS = {
    # Display: Cinzel
    "Cinzel-Bold.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/cinzel/static/Cinzel-Bold.ttf",
    "Cinzel-SemiBold.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/cinzel/static/Cinzel-SemiBold.ttf",
    "Cinzel-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/cinzel/static/Cinzel-Regular.ttf",
    
    # Header: Crimson Pro
    "CrimsonPro-SemiBold.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/crimsonpro/static/CrimsonPro-SemiBold.ttf",
    "CrimsonPro-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/crimsonpro/static/CrimsonPro-Regular.ttf",
    
    # Body: Alegreya Sans
    "AlegreyaSans-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/alegreyasans/AlegreyaSans-Regular.ttf",
    "AlegreyaSans-Medium.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/alegreyasans/AlegreyaSans-Medium.ttf",
    "AlegreyaSans-Italic.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/alegreyasans/AlegreyaSans-Italic.ttf",
    
    # Numeric: Barlow Semi Condensed
    "BarlowSemiCondensed-SemiBold.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/barlowsemicondensed/BarlowSemiCondensed-SemiBold.ttf",
    "BarlowSemiCondensed-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/barlowsemicondensed/BarlowSemiCondensed-Regular.ttf",
    
    # Mono: JetBrains Mono
    "JetBrainsMono-Regular.ttf": "https://raw.githubusercontent.com/google/fonts/main/ofl/jetbrainsmono/static/JetBrainsMono-Regular.ttf",
}

LICENSES = {
    "Cinzel_OFL.txt": "https://raw.githubusercontent.com/google/fonts/main/ofl/cinzel/OFL.txt",
    "CrimsonPro_OFL.txt": "https://raw.githubusercontent.com/google/fonts/main/ofl/crimsonpro/OFL.txt",
    "AlegreyaSans_OFL.txt": "https://raw.githubusercontent.com/google/fonts/main/ofl/alegreyasans/OFL.txt",
    "BarlowSemiCondensed_OFL.txt": "https://raw.githubusercontent.com/google/fonts/main/ofl/barlowsemicondensed/OFL.txt",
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

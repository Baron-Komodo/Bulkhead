import zipfile
import os

public_key = """
-----BEGIN PGP PUBLIC KEY BLOCK-----
xjMEauTdtBYJKwYBBAHaRw8BAQdAFBRVNwyyg83KhQZCxStGmfgGJeoAYxXW
KcSYP+NCWCLNI0xvcmROYXNob3UgPGxvcmRuYXNob3U3OEBnbWFpbC5jb20+
wsATBBMWCgCFBYJq5N20AwsJBwkQnW507tdaJ7hFFAAAAAAAHAAgc2FsdEBu
b3RhdGlvbnMub3BlbnBncGpzLm9yZwb2CvPebA0mN0WYJPwa5F/4IOhKALD7
CzosCjyp5iz6BRUKCA4MBBYAAgECGQECmwMCHgEWIQTkKRJoDzLmVn4+9Yad
bnTu11onuAAAaFUBAM5x/GBr9KMqFmdJ23yjdT3La7IIq+If8z60N6cvZP0I
AP0YLkKqzGNgkjRhORZCMF9YatrS50uYpQupncBGVVC5Dc44BGrk3bQSCisG
AQQBl1UBBQEBB0ARFSY9E2bAFoREoHKrVMmYGz/N38/4eYPdq0NWHUN+FwMB
CAfCvgQYFgoAcAWCauTdtAkQnW507tdaJ7hFFAAAAAAAHAAgc2FsdEBub3Rh
dGlvbnMub3BlbnBncGpzLm9yZ746j5+dq7D7ndOMJizvHNsuery1yIBTdRqw
E28OF5sDApsMFiEE5CkSaA8y5lZ+PvWGnW507tdaJ7gAAEz5AQDi5IPfpOvM
asNGudmIEcUsgwYXAyo5ctItqXWr0Fv2HAEA77eySPv40Mo0VLCHh/Ba6FuH
GwxBPsY5Xe/L7vUxagk=
=MK07
-----END PGP PUBLIC KEY BLOCK-----
"""

def create_installer():
    zip = zipfile.ZipFile("Bulkhead.zip", "w", zipfile.ZIP_DEFLATED)
    for file in os.listdir("build/"):
        filename = os.fsdecode(file)
        zip.write(filename)
    zip.close()


def install():
    desktop = os.path.join(os.path.join(os.environ['USERPROFILE']), 'Desktop')
    print(desktop)


def public_key():
    print(public_key)

if __name__ == "__main__":
    print("BULKHEAD INSTALLER v0.0.1 BETA")
    print("Please enter your choice")
    print("k - see public key")
    print("c - create installer (admin only)")
    print("i - install the game (only works on windows for now)")
    input_cmd = input("> ")
    while input_cmd != "k" and input_cmd != "c" and input_cmd != "i":
        input_cmd = input("> ")
        print(input_cmd)

    if input_cmd == "k":
        public_key()
    if input_cmd == "c":
        install()
    if input_cmd == "i":
        pass


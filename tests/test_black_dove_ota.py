"""Black Dove self-host wiring: configurable OTA URL and activation hint."""
import subprocess
import tempfile
import textwrap
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NATIVE = ROOT / "firmware/passport_device/main/native_services.cpp"
KCONFIG = ROOT / "firmware/passport_device/main/Kconfig.projbuild"
DEFAULTS = ROOT / "firmware/passport_device/sdkconfig.defaults"
EXAMPLE = ROOT / "deploy/xiaozhi/config.example.yaml"


class BlackDoveOtaTests(unittest.TestCase):
    def test_ota_url_is_kconfig_not_hardcoded_only(self):
        native = NATIVE.read_text()
        self.assertIn("CONFIG_PASSPORT_BLACK_DOVE_OTA_URL", native)
        self.assertIn("otaHost(", native)
        self.assertIn("在 %s 输入上面的验证码", native)
        self.assertNotIn("在 aipassport.soloworks.online 输入上面的验证码", native)
        kconfig = KCONFIG.read_text()
        self.assertIn('config PASSPORT_BLACK_DOVE_OTA_URL', kconfig)
        self.assertIn('CONFIG_PASSPORT_BLACK_DOVE_OTA_URL=', DEFAULTS.read_text())
        self.assertTrue(EXAMPLE.is_file())

    def test_ota_host_parses_https_url(self):
        native = NATIVE.read_text()
        start = native.index("void otaHost(const char* ota,char* out,size_t capacity){")
        end = native.index("\n// Curly quotes", start)
        body = native[start:end]
        source = textwrap.dedent(
            f"""\
            #include <cassert>
            #include <cstdio>
            #include <cstring>
            #include <algorithm>
            {body}
            int main() {{
                char host[64];
                otaHost("https://passport.example.com/xiaozhi/ota/", host, sizeof(host));
                assert(strcmp(host, "passport.example.com") == 0);
                otaHost("http://localhost:8000/xiaozhi/ota/", host, sizeof(host));
                assert(strcmp(host, "localhost") == 0);
                otaHost("https://aipassport.soloworks.online/xiaozhi/ota/", host, sizeof(host));
                assert(strcmp(host, "aipassport.soloworks.online") == 0);
                otaHost("", host, sizeof(host));
                assert(host[0] == 0);
                return 0;
            }}
            """
        )
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "ota_host.cpp"
            path.write_text(source)
            bin_path = Path(tmp) / "ota_host"
            subprocess.run(["c++", "-std=c++20", "-O0", str(path), "-o", str(bin_path)], check=True)
            subprocess.run([str(bin_path)], check=True)


if __name__ == "__main__":
    unittest.main()

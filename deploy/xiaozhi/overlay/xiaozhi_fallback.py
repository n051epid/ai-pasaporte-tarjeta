"""Black-dove ASR: official XiaoZhi cloud first, local SenseVoice only if that fails."""
import asyncio
import json
import urllib.request

import opuslib_next
import websockets
from config.logger import setup_logging
from core.providers.asr.base import ASRProviderBase
from core.providers.asr.dto.dto import InterfaceType

TAG = __name__
logger = setup_logging()
OTA = "https://api.tenclass.net/xiaozhi/ota/"
FRAME = 960  # 60 ms at 16 kHz


class ASRProvider(ASRProviderBase):
    def __init__(self, config: dict, delete_audio_file: bool):
        super().__init__()
        self.interface_type = InterfaceType.LOCAL
        self.delete_audio_file = delete_audio_file
        self.output_dir = config.get("output_dir") or "/tmp"
        self.device_mac = (config.get("device_mac") or "98:c3:77:f4:45:b8").lower()
        self._encoder = opuslib_next.Encoder(16000, 1, opuslib_next.APPLICATION_AUDIO)
        self._local = None
        self._fallback = {
            "model_dir": config.get("model_dir") or "models/SenseVoiceSmall",
            "output_dir": config.get("output_dir") or "tmp/",
            "language": config.get("language") or "auto",
        }
        logger.bind(tag=TAG).info("语音识别优先走在线小智，本地模型尚未加载")

    def _transcriber(self):
        octets = self.device_mac.split(":")
        octets[0] = "%02x" % (int(octets[0], 16) | 2)
        mac = ":".join(octets)
        client = "61692d70-6173-4000-8000-" + mac.replace(":", "")
        body = json.dumps({"mac_address": mac, "uuid": client}).encode()
        request = urllib.request.Request(
            OTA, data=body, method="POST",
            headers={
                "Device-Id": mac,
                "Client-Id": client,
                "User-Agent": "ai-passport/1",
                "Content-Type": "application/json",
            },
        )
        with urllib.request.urlopen(request, timeout=8) as resp:
            reply = json.loads(resp.read().decode())
        code = (reply.get("activation") or {}).get("code")
        if code:
            raise RuntimeError("在线小智未绑定，激活码 %s" % code)
        socket = reply.get("websocket") or {}
        url = socket.get("url") or ""
        if not url.startswith("wss://"):
            raise RuntimeError("在线小智没有返回语音地址")
        return mac, client, url, socket.get("token") or ""

    def _opus(self, pcm: bytes):
        width = FRAME * 2
        packets = []
        for start in range(0, len(pcm), width):
            chunk = pcm[start:start + width]
            if len(chunk) < width:
                chunk += b"\x00" * (width - len(chunk))
            packets.append(self._encoder.encode(chunk, FRAME))
        return packets

    async def _cloud(self, pcm: bytes) -> str:
        mac, client, url, token = await asyncio.to_thread(self._transcriber)
        headers = {"Protocol-Version": "1", "Device-Id": mac, "Client-Id": client}
        if token:
            headers["Authorization"] = token if " " in token else "Bearer " + token
        hello = {
            "type": "hello",
            "version": 1,
            "transport": "websocket",
            "features": {"mcp": False},
            "audio_params": {
                "format": "opus",
                "sample_rate": 16000,
                "channels": 1,
                "frame_duration": 60,
            },
        }
        try:
            socket = await websockets.connect(
                url, additional_headers=headers, open_timeout=8, close_timeout=2, max_size=2**20,
            )
        except TypeError:
            socket = await websockets.connect(
                url, extra_headers=headers, open_timeout=8, close_timeout=2, max_size=2**20,
            )
        try:
            await socket.send(json.dumps(hello))
            await asyncio.wait_for(socket.recv(), 8)
            await socket.send(json.dumps({"type": "listen", "state": "start", "mode": "manual"}))
            for packet in self._opus(pcm):
                await socket.send(packet)
            await socket.send(json.dumps({"type": "listen", "state": "stop"}))
            deadline = asyncio.get_running_loop().time() + 12
            while True:
                left = deadline - asyncio.get_running_loop().time()
                if left <= 0:
                    raise TimeoutError("在线小智没有返回识别文本")
                message = await asyncio.wait_for(socket.recv(), left)
                if isinstance(message, (bytes, bytearray)):
                    continue
                item = json.loads(message)
                if item.get("type") == "stt":
                    return str(item.get("text") or "").strip()
        finally:
            await socket.close()

    def _local_asr(self):
        if self._local is None:
            logger.bind(tag=TAG).warning("在线小智识别失败，开始加载本地 SenseVoice")
            from core.providers.asr.fun_local import ASRProvider as Local
            self._local = Local(self._fallback, self.delete_audio_file)
        return self._local

    async def speech_to_text(self, opus_data, session_id, artifacts=None):
        pcm = artifacts.pcm_bytes if artifacts is not None else b""
        if not pcm:
            return "", None
        try:
            text = await asyncio.wait_for(self._cloud(pcm), 20)
            logger.bind(tag=TAG).info("在线小智识别完成，%d 字" % len(text))
            return text, None
        except Exception as exc:
            logger.bind(tag=TAG).warning("在线小智识别不可用: %s" % exc)
            return await self._local_asr().speech_to_text(opus_data, session_id, artifacts)

"""LangChain agent REPL that drives the robot over BLE.

Run:
    uv run python main.py

Env:
    OPENAI_API_KEY   required for the default model
    AGENT_MODEL      optional, defaults to "openai:gpt-4o-mini"
    DEVICE_NAME      optional, defaults to "ESP32_Commander"
"""

from __future__ import annotations

import asyncio
import ctypes
import sys

from dotenv import load_dotenv
from langchain.agents import create_agent
from langchain_openrouter import ChatOpenRouter
from langchain.agents.middleware import TodoListMiddleware

from audio.walkie_audio import WalkieAudio

from controller import PROMPT_MIDDLEWARE, TOOLS, robot

from bleak.backends.winrt.util import uninitialize_sta
uninitialize_sta()


_CO_E_NOTINITIALIZED = -2147221008


def _release_sta_apartment() -> None:
    """Fully release the STA COM apartment on the current thread.

    Python on Windows plus libraries pulled in by ``WalkieAudio`` (whisper,
    piper, sounddevice, silero-vad, ...) each bump the COM init ref count.
    Bleak's ``uninitialize_sta()`` only calls ``CoUninitialize`` once, so the
    apartment can remain STA. When that happens, ``assert_mta`` falls back to a
    Windows-message-pump check that is never serviced under asyncio's
    ``ProactorEventLoop`` and BLE scanning fails with
    "callbacks are not working".

    Looping ``CoUninitialize`` until the apartment is truly uninitialized lets
    WinRT initialize MTA itself when scanning starts.
    """
    ole32 = ctypes.windll.ole32
    apt_type = ctypes.c_int(-1)
    apt_qual = ctypes.c_int(-1)
    for _ in range(32):
        hr = ole32.CoGetApartmentType(ctypes.byref(apt_type), ctypes.byref(apt_qual))
        if hr == _CO_E_NOTINITIALIZED or hr == (_CO_E_NOTINITIALIZED & 0xFFFFFFFF):
            return
        if hr != 0:
            return
        ole32.CoUninitialize()


async def run_repl() -> None:
    model = ChatOpenRouter(
        model="google/gemini-3-flash-preview:turbo",
    )
    agent = create_agent(
        model=model,
        tools=TOOLS,
        middleware=[PROMPT_MIDDLEWARE, TodoListMiddleware()],
    )
    walkie_audio = WalkieAudio(
        "whisper",
        "piper",
        tts_config={"voice_path": "./en_US-hfc_female-medium.onnx"},
    )

    _release_sta_apartment()

    await robot.connect()
    try:
        print("\nRobot agent ready. Speak a command, or say 'exit' to quit.")
        await walkie_audio.aspeak("Hello, I'm ready. What would you like me to do?")
        while True:
            print("\nlistening...")
            user_input = (await walkie_audio.alisten()).strip()
            if not user_input:
                continue
            print(f"you> {user_input}")
            if user_input.lower().rstrip(".!?") in {"exit", "quit", "goodbye", "stop"}:
                await walkie_audio.aspeak("Goodbye!")
                break

            result = await agent.ainvoke(
                {"messages": [{"role": "user", "content": user_input}]}
            )
            response = result["messages"][-1].content
            print(f"\nagent> {response}")
            if response:
                await walkie_audio.aspeak(response)
    finally:
        await robot.disconnect()


def main() -> None:
    load_dotenv()
    try:
        asyncio.run(run_repl())
    except KeyboardInterrupt:
        print("\nInterrupted.")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""
Renders C64 title screens with the app's own CRT shaders into the pictures of
the website's "Looks like it sounds" section.

    python Tools/render_website_titles.py [game ...]

Without arguments it renders all of TITLES, otherwise only the games named, like
"wizball". The picture is the one the app shows first: the loading screen (hint
L), or else the first screenshot. Each game gives two files in docs/titles:
<name>.webp, the C1702 Bedroom monitor, and <name>-small.webp, just the tube.

docs/titles/titles.js lists all of TITLES, the page picks from it at random. A
new title is one more line in TITLES.

The shaders and overlays come from Data/CRTEmulation, the settings are the
defaults from SharedPreferences.h. The passes follow lime_CRTEmulation.cpp, the
palette and color matching colodore.cpp and ColorMatch.cpp. The dust is left out.

Windows only (WGL), needs ffmpeg in the path.
"""

import ctypes
import json
import math
import re
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from ctypes import wintypes
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCREENSHOTS = ROOT / "Data" / "Screenshots" / "MUSICIANS"
CRT_DATA = ROOT / "Data" / "CRTEmulation"
SHADERS = CRT_DATA / "Shaders"
OVERLAY = CRT_DATA / "Overlays" / "C1702 Bedroom"
OUTPUT = ROOT / "docs" / "titles"

# Game, title and composer, mostly from HVSC's Top 100 and Skytopia's list of the best game tunes
TITLES = (
    ("G/Galway_Martin/wizball", "Wizball", "Martin Galway"),
    ("D/Daglish_Ben/last_ninja", "The Last Ninja", "Ben Daglish & Anthony Lees"),
    ("H/Hubbard_Rob/sanxion", "Sanxion", "Rob Hubbard"),
    ("H/Hubbard_Rob/commando", "Commando", "Rob Hubbard"),
    ("H/Hubbard_Rob/international_karate", "International Karate", "Rob Hubbard"),
    ("T/Tel_Jeroen/cybernoid_ii", "Cybernoid II", "Jeroen Tel"),
    ("H/Hubbard_Rob/monty_on_the_run", "Monty on the Run", "Rob Hubbard"),
    ("T/Tel_Jeroen/cybernoid", "Cybernoid", "Jeroen Tel"),
    ("G/Galway_Martin/rambo_first_blood_part_ii", "Rambo: First Blood Part II", "Martin Galway"),
    ("G/Gray_Matt/last_ninja_2", "Last Ninja 2", "Matt Gray"),
    ("G/Gray_Fred/mutants", "Mutants", "Fred Gray"),
    ("H/Hubbard_Rob/knucklebusters", "Knucklebusters", "Rob Hubbard"),
    ("G/Galway_Martin/arkanoid", "Arkanoid", "Martin Galway"),
    ("H/Hubbard_Rob/skate_or_die_intro", "Skate or Die", "Rob Hubbard"),
    ("F/Follin_Tim/ghouls_n_ghosts", "Ghouls'n Ghosts", "Tim Follin"),
    ("C/Cooksey_Mark/ghosts_n_goblins", "Ghosts'n Goblins", "Mark Cooksey"),
    ("H/Hubbard_Rob/nemesis_the_warlock", "Nemesis the Warlock", "Rob Hubbard"),
    ("G/Galway_Martin/green_beret", "Green Beret", "Martin Galway"),
    ("B/Brennan_Neil/way_of_the_exploding_fist", "The Way of the Exploding Fist", "Neil Brennan"),
    ("D/Dunn_Jonathan/platoon", "Platoon", "Jonathan Dunn"),
    ("H/Huelsbeck_Chris/r-type", "R-Type", "Chris Hülsbeck & Ramiro Vaca"),
    ("T/Tel_Jeroen/golden_axe", "Golden Axe", "Jeroen Tel"),
    ("D/Daglish_Ben/cobra", "Cobra", "Ben Daglish"),
    ("T/Tel_Jeroen/myth", "Myth", "Jeroen Tel"),
    ("H/Hubbard_Rob/master_of_magic", "The Master of Magic", "Rob Hubbard"),
    ("T/Tel_Jeroen/turbo_outrun", "Turbo Out Run", "Jeroen Tel"),
    ("D/Daglish_Ben/trap", "Trap", "Ben Daglish"),
    ("B/Bjerregaard_Johannes/stormlord", "Stormlord", "Johannes Bjerregaard & Jeroen Tel"),
    ("H/Hubbard_Rob/spellbound", "Spellbound", "Rob Hubbard"),
    ("G/Galway_Martin/parallax", "Parallax", "Martin Galway"),
    ("H/Hubbard_Rob/ik_plus", "IK+", "Rob Hubbard"),
    ("D/Deenen_Charles/zamzara", "Zamzara", "Charles Deenen"),
    ("G/Galway_Martin/comic_bakery", "Comic Bakery", "Martin Galway"),
    ("G/Galway_Martin/yie_ar_kung_fu", "Yie Ar Kung-Fu", "Martin Galway"),
    ("G/Gray_Fred/hysteria", "Hysteria", "Fred Gray"),
    ("J/Joseph_Richard/defender_of_the_crown", "Defender of the Crown", "Richard Joseph"),
    ("H/Huelsbeck_Chris/to_be_on_top", "To be on Top", "Chris Hülsbeck"),
    ("W/Walker_Martin/armalyte", "Armalyte", "Martin Walker"),
    ("H/Hubbard_Rob/mega_apocalypse", "Mega Apocalypse", "Rob Hubbard"),
    ("D/Dunn_Jonathan/robocop", "RoboCop", "Jonathan Dunn"),
    ("G/Galway_Martin/game_over", "Game Over", "Martin Galway"),
    ("G/Gray_Matt/driller", "Driller", "Matt Gray"),
    ("G/Galway_Martin/times_of_lore", "Times of Lore", "Martin Galway"),
    ("H/Hubbard_Rob/one_man_and_his_droid", "One Man and his Droid", "Rob Hubbard"),
    ("T/Tel_Jeroen/savage", "Savage", "Jeroen Tel"),
    ("H/Hubbard_Rob/ace_2", "ACE 2", "Rob Hubbard"),
    ("H/Hubbard_Rob/thrust", "Thrust", "Rob Hubbard"),
    ("F/Follin_Tim/gauntlet_iii", "Gauntlet III", "Tim & Geoff Follin"),
    ("H/Hatlelid_Kris/grand_prix_circuit", "Grand Prix Circuit", "Kris Hatlelid"),
    ("B/Bjerregaard_Johannes/nightdawn", "Nightdawn", "Johannes Bjerregaard"),
    ("F/Follin_Tim/bionic_commando", "Bionic Commando", "Tim Follin"),
    ("H/Hubbard_Rob/gerry_the_germ", "Gerry the Germ", "Rob Hubbard"),
    ("T/Tel_Jeroen/eliminator", "Eliminator", "Jeroen Tel"),
    ("C/Cooksey_Mark/ramparts", "Ramparts", "Mark Cooksey"),
    ("G/Galway_Martin/miami_vice", "Miami Vice", "Martin Galway"),
    ("H/Hubbard_Rob/warhawk", "Warhawk", "Rob Hubbard"),
    ("G/Galway_Martin/mikie", "Mikie", "Martin Galway"),
    ("T/Tel_Jeroen/hawkeye", "Hawkeye", "Jeroen Tel"),
    ("G/Galway_Martin/short_circuit", "Short Circuit", "Martin Galway"),
    ("H/Hubbard_Rob/hollywood_or_bust", "Hollywood or Bust", "Rob Hubbard"),
    ("H/Hubbard_Rob/kentilla", "Kentilla", "Rob Hubbard"),
    ("G/Galway_Martin/terra_cresta", "Terra Cresta", "Martin Galway"),
    ("B/Beben_Wally/tetris", "Tetris", "Wally Beben"),
    ("G/Gray_Fred/batman_the_caped_crusader", "Batman: The Caped Crusader", "Fred Gray"),
    ("H/Hubbard_Rob/last_v8", "The Last V8", "Rob Hubbard"),
    ("T/Tel_Jeroen/alloyrun", "Alloyrun", "Jeroen Tel"),
    ("F/Follin_Tim/black_lamp", "Black Lamp", "Tim Follin"),
    ("V/Vaca_Ramiro/turrican", "Turrican", "Chris Hülsbeck & Ramiro Vaca"),
    ("O/Ouwehand_Reyn/flimbos_quest_intro", "Flimbo's Quest", "Reyn Ouwehand"),
    ("F/Follin_Tim/l_e_d_storm", "L.E.D. Storm", "Tim Follin"),
    ("H/Hubbard_Rob/thing_on_a_spring", "Thing on a Spring", "Rob Hubbard"),
    ("D/Dunn_Jonathan/arkanoid-revenge_of_doh", "Arkanoid: Revenge of Doh", "Jonathan Dunn"),
    ("G/Gray_Fred/shadowfire", "Shadowfire", "Fred Gray"),
    ("C/Cooksey_Mark/paperboy", "Paperboy", "Mark Cooksey"),
    ("G/Galway_Martin/slap_fight", "Slap Fight", "Martin Galway"),
    ("C/Clarke_Peter/bubble_bobble", "Bubble Bobble", "Peter Clarke"),
    ("G/Galway_Martin/yie_ar_kung_fu_ii", "Yie Ar Kung-Fu II", "Martin Galway"),
)

MONITOR_SIZE = (2272, 1278)     # twice the width of the page's text column
TUBE_SIZE = (400, 302)
PAGE_BACKGROUND = (0.0, 0.0, 15 / 255)      # --bg in docs/style.css

SCREEN_W, SCREEN_H = 320, 200
BORDER_X, BORDER_Y = 32, 36
FRAME_W, FRAME_H = SCREEN_W + BORDER_X * 2, SCREEN_H + BORDER_Y * 2
TUBE_SCALE = 4
TRUE_PAL_X = 0.937
PAL_HZ = 50.125
NTSC_HZ = 59.826

# Bloom and phosphor have settled after this many
FRAMES = 60


def fail(text):
    sys.exit("error: " + text)


# ----------------------------------------------------------------------------
# OpenGL
# ----------------------------------------------------------------------------

GL_ONE = 1
GL_TRIANGLE_FAN = 0x0006
GL_ONE_MINUS_SRC_ALPHA = 0x0303
GL_BLEND = 0x0BE2
GL_UNPACK_ALIGNMENT = 0x0CF5
GL_PACK_ALIGNMENT = 0x0D05
GL_TEXTURE_2D = 0x0DE1
GL_TEXTURE_BORDER_COLOR = 0x1004
GL_UNSIGNED_BYTE = 0x1401
GL_FLOAT = 0x1406
GL_RGB = 0x1907
GL_RGBA = 0x1908
GL_NEAREST = 0x2600
GL_LINEAR = 0x2601
GL_LINEAR_MIPMAP_NEAREST = 0x2701
GL_LINEAR_MIPMAP_LINEAR = 0x2703
GL_TEXTURE_MAG_FILTER = 0x2800
GL_TEXTURE_MIN_FILTER = 0x2801
GL_TEXTURE_WRAP_S = 0x2802
GL_TEXTURE_WRAP_T = 0x2803
GL_REPEAT = 0x2901
GL_COLOR_BUFFER_BIT = 0x4000
GL_RGB8 = 0x8051
GL_RGBA8 = 0x8058
GL_TEXTURE_3D = 0x806F
GL_CLAMP_TO_BORDER = 0x812D
GL_CLAMP_TO_EDGE = 0x812F
GL_R32F = 0x822E
GL_R8UI = 0x8232
GL_MIRRORED_REPEAT = 0x8370
GL_TEXTURE0 = 0x84C0
GL_RGB32F = 0x8815
GL_RGBA16F = 0x881A
GL_ARRAY_BUFFER = 0x8892
GL_STREAM_DRAW = 0x88E0
GL_FRAGMENT_SHADER = 0x8B30
GL_VERTEX_SHADER = 0x8B31
GL_COMPILE_STATUS = 0x8B81
GL_LINK_STATUS = 0x8B82
GL_COLOR_ATTACHMENT0 = 0x8CE0
GL_FRAMEBUFFER_COMPLETE = 0x8CD5
GL_FRAMEBUFFER = 0x8D40
GL_RED_INTEGER = 0x8D94

INT, UINT, FLOAT, PTR = ctypes.c_int, ctypes.c_uint, ctypes.c_float, ctypes.c_void_p

GL_FUNCTIONS = {
    "ActiveTexture": (None, UINT),
    "AttachShader": (None, UINT, UINT),
    "BindBuffer": (None, UINT, UINT),
    "BindFramebuffer": (None, UINT, UINT),
    "BindTexture": (None, UINT, UINT),
    "BindVertexArray": (None, UINT),
    "BlendFunc": (None, UINT, UINT),
    "BufferData": (None, UINT, ctypes.c_ssize_t, PTR, UINT),
    "CheckFramebufferStatus": (UINT, UINT),
    "Clear": (None, UINT),
    "ClearColor": (None, FLOAT, FLOAT, FLOAT, FLOAT),
    "CompileShader": (None, UINT),
    "CreateProgram": (UINT,),
    "CreateShader": (UINT, UINT),
    "DeleteFramebuffers": (None, INT, PTR),
    "DeleteTextures": (None, INT, PTR),
    "Disable": (None, UINT),
    "DrawArrays": (None, UINT, INT, INT),
    "Enable": (None, UINT),
    "EnableVertexAttribArray": (None, UINT),
    "FramebufferTexture2D": (None, UINT, UINT, UINT, UINT, INT),
    "GenBuffers": (None, INT, PTR),
    "GenFramebuffers": (None, INT, PTR),
    "GenTextures": (None, INT, PTR),
    "GenVertexArrays": (None, INT, PTR),
    "GenerateMipmap": (None, UINT),
    "GetError": (UINT,),
    "GetProgramInfoLog": (None, UINT, INT, PTR, PTR),
    "GetProgramiv": (None, UINT, UINT, PTR),
    "GetShaderInfoLog": (None, UINT, INT, PTR, PTR),
    "GetShaderiv": (None, UINT, UINT, PTR),
    "GetUniformLocation": (INT, UINT, ctypes.c_char_p),
    "LinkProgram": (None, UINT),
    "PixelStorei": (None, UINT, INT),
    "ReadPixels": (None, INT, INT, INT, INT, UINT, UINT, PTR),
    "ShaderSource": (None, UINT, INT, PTR, PTR),
    "TexImage2D": (None, UINT, INT, INT, INT, INT, INT, UINT, UINT, PTR),
    "TexImage3D": (None, UINT, INT, INT, INT, INT, INT, INT, UINT, UINT, PTR),
    "TexParameterfv": (None, UINT, UINT, PTR),
    "TexParameteri": (None, UINT, UINT, INT),
    "Uniform1f": (None, INT, FLOAT),
    "Uniform1i": (None, INT, INT),
    "Uniform2f": (None, INT, FLOAT, FLOAT),
    "Uniform3f": (None, INT, FLOAT, FLOAT, FLOAT),
    "UseProgram": (None, UINT),
    "VertexAttribPointer": (None, UINT, INT, UINT, ctypes.c_ubyte, INT, PTR),
    "Viewport": (None, INT, INT, INT, INT),
}


class GL:
    """The functions above without their gl prefix, on a hidden window's context"""

    def __init__(self):
        user32, gdi32, opengl32 = (ctypes.WinDLL(name) for name in ("user32", "gdi32", "opengl32"))

        user32.CreateWindowExW.restype = wintypes.HWND
        user32.CreateWindowExW.argtypes = [wintypes.DWORD, wintypes.LPCWSTR, wintypes.LPCWSTR, wintypes.DWORD, INT, INT, INT, INT,
                                           wintypes.HWND, wintypes.HMENU, wintypes.HINSTANCE, wintypes.LPVOID]
        user32.GetDC.restype = wintypes.HDC
        user32.GetDC.argtypes = [wintypes.HWND]
        gdi32.ChoosePixelFormat.argtypes = [wintypes.HDC, PTR]
        gdi32.SetPixelFormat.argtypes = [wintypes.HDC, INT, PTR]
        opengl32.wglCreateContext.restype = PTR
        opengl32.wglCreateContext.argtypes = [wintypes.HDC]
        opengl32.wglMakeCurrent.argtypes = [wintypes.HDC, PTR]
        opengl32.wglGetProcAddress.restype = PTR
        opengl32.wglGetProcAddress.argtypes = [ctypes.c_char_p]

        dc = user32.GetDC(user32.CreateWindowExW(0, "STATIC", "crt", 0, 0, 0, 16, 16, None, None, None, None))

        # PIXELFORMATDESCRIPTOR: window + OpenGL, 32 bit color, 24 bit depth, 8 bit stencil
        descriptor = ctypes.create_string_buffer(struct.pack("<HHI20B3I", 40, 1, 0x24, 0, 32, *[0] * 13, 24, 8, 0, 0, 0, 0, 0, 0), 40)
        gdi32.SetPixelFormat(dc, gdi32.ChoosePixelFormat(dc, descriptor), descriptor)

        context = opengl32.wglCreateContext(dc)
        if not context or not opengl32.wglMakeCurrent(dc, context):
            fail("no OpenGL context")

        for name, (result, *arguments) in GL_FUNCTIONS.items():
            if address := opengl32.wglGetProcAddress(b"gl" + name.encode()):
                function = ctypes.WINFUNCTYPE(result, *arguments)(address)
            else:
                # OpenGL 1.1 comes from the dll itself
                function = getattr(opengl32, "gl" + name)
                function.restype = result
                function.argtypes = arguments

            setattr(self, name, function)

        self.BindVertexArray(self.generate("VertexArrays"))
        self.BindBuffer(GL_ARRAY_BUFFER, self.generate("Buffers"))
        self.EnableVertexAttribArray(0)
        self.EnableVertexAttribArray(1)
        self.VertexAttribPointer(0, 4, GL_FLOAT, 0, 24, 0)
        self.VertexAttribPointer(1, 2, GL_FLOAT, 0, 24, 16)
        self.PixelStorei(GL_UNPACK_ALIGNMENT, 1)
        self.PixelStorei(GL_PACK_ALIGNMENT, 1)

    def generate(self, kind):
        name = UINT()
        getattr(self, "Gen" + kind)(1, ctypes.byref(name))
        return name.value


gl = GL()


class Texture:
    def __init__(self, width, height, internal_format=GL_RGBA8, mipmaps=False):
        self.id = gl.generate("Textures")
        self.width, self.height = width, height
        self.internal_format = internal_format
        self.mipmaps = mipmaps
        self.type = GL_TEXTURE_2D
        self.framebuffer = 0

    def upload(self, source_format, source_type, data):
        gl.ActiveTexture(GL_TEXTURE0)
        gl.BindTexture(self.type, self.id)
        gl.TexImage2D(self.type, 0, self.internal_format, self.width, self.height, 0, source_format, source_type, data)
        if self.mipmaps:
            gl.GenerateMipmap(self.type)
        return self

    def bind_as_target(self):
        if not self.framebuffer:
            self.upload(GL_RGBA, GL_FLOAT, None)
            self.framebuffer = gl.generate("Framebuffers")
            gl.BindFramebuffer(GL_FRAMEBUFFER, self.framebuffer)
            gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, self.id, 0)
            if gl.CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE:
                fail("incomplete framebuffer")
            self.clear((0.0, 0.0, 0.0), 0.0)

        gl.BindFramebuffer(GL_FRAMEBUFFER, self.framebuffer)

    def clear(self, color, alpha=1.0):
        self.bind_as_target()
        gl.ClearColor(*color, alpha)
        gl.Clear(GL_COLOR_BUFFER_BIT)

    def release(self):
        gl.DeleteTextures(1, ctypes.byref(UINT(self.id)))
        if self.framebuffer:
            gl.DeleteFramebuffers(1, ctypes.byref(UINT(self.framebuffer)))


class Channel:
    """A texture as one pass samples it"""

    def __init__(self, texture, linear=True, wrap=GL_CLAMP_TO_EDGE):
        self.texture, self.linear, self.wrap = texture, linear, wrap

    def bind(self, unit):
        kind = self.texture.type
        mag = GL_LINEAR if self.linear else GL_NEAREST
        mip = GL_LINEAR_MIPMAP_LINEAR if self.linear else GL_LINEAR_MIPMAP_NEAREST

        gl.ActiveTexture(GL_TEXTURE0 + unit)
        gl.BindTexture(kind, self.texture.id)
        gl.TexParameteri(kind, GL_TEXTURE_MAG_FILTER, mag)
        gl.TexParameteri(kind, GL_TEXTURE_MIN_FILTER, mip if self.texture.mipmaps else mag)
        gl.TexParameteri(kind, GL_TEXTURE_WRAP_S, self.wrap)
        gl.TexParameteri(kind, GL_TEXTURE_WRAP_T, self.wrap)
        gl.TexParameterfv(kind, GL_TEXTURE_BORDER_COLOR, (FLOAT * 4)(0.0, 0.0, 0.0, 1.0))


# Both prefixes as in lime_shaderTarget.cpp
VERTEX_SHADER = """#version 410 core
uniform vec3 iResolution;
layout (location = 0) in vec4 aPos;
layout (location = 1) in vec2 aTexCoord;
out vec2 fragCoord;

void main ()
{
    vec2 clip_space = aPos.xy / iResolution.xy * 2 - 1;
    gl_Position = vec4 ( clip_space * vec2 ( 1, -1 ), 1.0, aPos.w );
    fragCoord = aTexCoord;
}
"""

FRAGMENT_PREFIX = """#version 410 core
in vec2 fragCoord;
out vec4 fragColor;
uniform vec3 iResolution;
uniform float iScale;
uniform float iTime;
uniform int iFrame;
"""


def shader_source(path):
    return re.sub(r'#include "(.*?)"', lambda match: shader_source(SHADERS / match[1]), path.read_text(encoding="utf-8-sig"))


class Pass:
    """One of the app's shaders, samplers are its iChannel types"""

    def __init__(self, name, samplers):
        channels = "".join(f"uniform {sampler} iChannel{i};\n" for i, sampler in enumerate(samplers))

        self.program = gl.CreateProgram()
        self.attach(name, GL_VERTEX_SHADER, VERTEX_SHADER)
        self.attach(name, GL_FRAGMENT_SHADER, FRAGMENT_PREFIX + channels + shader_source(SHADERS / f"{name}.glsl"))
        gl.LinkProgram(self.program)
        self.check(name, gl.GetProgramiv, gl.GetProgramInfoLog, self.program, GL_LINK_STATUS)

    def attach(self, name, kind, source):
        shader = gl.CreateShader(kind)
        text = ctypes.c_char_p(source.encode())
        gl.ShaderSource(shader, 1, ctypes.byref(text), None)
        gl.CompileShader(shader)
        self.check(name, gl.GetShaderiv, gl.GetShaderInfoLog, shader, GL_COMPILE_STATUS)
        gl.AttachShader(self.program, shader)

    @staticmethod
    def check(name, get_status, get_log, handle, status):
        ok = INT()
        get_status(handle, status, ctypes.byref(ok))
        if not ok.value:
            log = ctypes.create_string_buffer(4096)
            get_log(handle, len(log), None, log)
            fail(f"{name}.glsl: {log.value.decode()}")

    def set_uniform(self, name, value):
        # The compiler drops unused ones
        location = gl.GetUniformLocation(self.program, name.encode())
        if location < 0:
            return

        if isinstance(value, tuple):
            getattr(gl, f"Uniform{len(value)}f")(location, *value)
        elif isinstance(value, int):
            gl.Uniform1i(location, value)
        else:
            gl.Uniform1f(location, value)

    def draw(self, target, channels, rect=None, blend=None, **uniforms):
        """blend is the factor for what is already there, None replaces it"""
        target.bind_as_target()
        gl.Viewport(0, 0, target.width, target.height)
        gl.UseProgram(self.program)

        for unit, channel in enumerate(channels):
            channel.bind(unit)
            self.set_uniform(f"iChannel{unit}", unit)

        self.set_uniform("iResolution", (float(target.width), float(target.height), 1.0))
        self.set_uniform("iScale", 1.0)
        for name, value in uniforms.items():
            self.set_uniform(name, value)

        x, y, w, h = rect or (0, 0, target.width, target.height)
        quad = (x,     y + h, 1, 1, 0, 0,
                x + w, y + h, 1, 1, 1, 0,
                x + w, y,     1, 1, 1, 1,
                x,     y,     1, 1, 0, 1)
        gl.BufferData(GL_ARRAY_BUFFER, 4 * len(quad), (FLOAT * len(quad))(*quad), GL_STREAM_DRAW)

        if blend is None:
            gl.Disable(GL_BLEND)
        else:
            gl.Enable(GL_BLEND)
            gl.BlendFunc(GL_ONE, blend)

        gl.DrawArrays(GL_TRIANGLE_FAN, 0, 4)

        if target.mipmaps:
            gl.ActiveTexture(GL_TEXTURE0)
            gl.BindTexture(GL_TEXTURE_2D, target.id)
            gl.GenerateMipmap(GL_TEXTURE_2D)


# ----------------------------------------------------------------------------
# Pictures, always as (width, height, RGBA bytes) with the top row first
# ----------------------------------------------------------------------------

def load_picture(path):
    size = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", path],
                          capture_output=True, check=True, text=True).stdout
    pixels = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "rgba", "-"],
                            capture_output=True, check=True).stdout
    width, height = (int(n) for n in size.split()[0].split(",")[:2])
    return width, height, pixels


def save_picture(path, width, height, pixels, quality):
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", f"{width}x{height}", "-i", "-",
                    "-c:v", "libwebp", "-quality", str(quality), "-compression_level", "6", path], input=pixels, check=True)


def flipped(width, height, pixels):
    row = width * 4
    return b"".join(pixels[y * row:(y + 1) * row] for y in reversed(range(height)))


def premultiplied(pixels):
    out = bytearray(pixels)
    alpha = out[3::4]
    for channel in range(3):
        out[channel::4] = bytes((color * a + 127) // 255 for color, a in zip(out[channel::4], alpha))
    return bytes(out)


def to_texture(width, height, pixels):
    return Texture(width, height, mipmaps=True).upload(GL_RGBA, GL_UNSIGNED_BYTE, flipped(width, height, pixels))


def alpha_bounds(width, height, pixels, is_inside):
    """The smallest (x, y, width, height) around all alpha values is_inside accepts"""
    alpha = pixels[3::4]
    rows = [y for y in range(height) if any(map(is_inside, set(alpha[y * width:(y + 1) * width])))]
    columns = [x for x in range(width) if any(map(is_inside, set(alpha[x::width])))]
    return columns[0], rows[0], columns[-1] + 1 - columns[0], rows[-1] + 1 - rows[0]


# ----------------------------------------------------------------------------
# Screenshot to VIC-II color indices
# ----------------------------------------------------------------------------

# First luma, revised luma, chroma angle (0 = grey), as in colodore.h
VIC2_COLORS = ((0, 0, 0), (32, 32, 0), (8, 10, 4), (24, 20, 12), (16, 12, 2), (16, 16, 10), (8, 8, 15), (24, 24, 7),
               (16, 12, 5), (8, 8, 6), (16, 16, 4), (8, 10, 0), (16, 15, 0), (24, 24, 10), (16, 15, 15), (24, 20, 0))

HUE_SECTOR = 360 / 16
PAL_GAMMA, SRGB_GAMMA = 2.8, 2.2


def chroma_angle(sector):
    return HUE_SECTOR / 2 + sector * HUE_SECTOR


def polar(rgb):
    """(luma, chroma, hue) of an sRGB color"""
    red, green, blue = (255 * (value / 255) ** (SRGB_GAMMA / PAL_GAMMA) for value in rgb)
    luma = 0.299 * red + 0.587 * green + 0.114 * blue
    v = (red - luma) / 1.14
    u = (blue - luma) / 2.029
    return 0.299 * rgb[0] + 0.587 * rgb[1] + 0.114 * rgb[2], math.hypot(u, v), math.degrees(math.atan2(v, u))


def reference_lumas():
    """Of the Colodore palette at brightness 60, contrast 100, saturation 55"""
    brightness, contrast, saturation = 10, 1.2, 90 * 0.55

    def to_srgb(value):
        return int(min(255, 255 * (int(max(0, min(255, value))) / 255) ** (PAL_GAMMA / SRGB_GAMMA)) + 0.5)

    lumas = []
    for _, revised, sector in VIC2_COLORS:
        y = int(max(0, min(255, revised * 8 * contrast + brightness)))
        angle = math.radians(chroma_angle(sector))
        u = math.cos(angle) * saturation * contrast if sector else 0
        v = math.sin(angle) * saturation * contrast if sector else 0
        lumas.append(polar((to_srgb(y + 1.14 * v), to_srgb(y - 0.396 * u - 0.581 * v), to_srgb(y + 2.029 * u)))[0])
    return lumas


REFERENCE_LUMAS = reference_lumas()


def match_costs(rgb):
    """{VIC-II index: cost} of the indices this color may take"""
    luma, chroma, hue = polar(rgb)
    is_grey = chroma <= 8
    costs = {}

    for index, (_, _, sector) in enumerate(VIC2_COLORS):
        if is_grey == bool(sector):
            continue

        sectors_off = 0
        if sector:
            difference = abs(hue - chroma_angle(sector)) % 360
            sectors_off = min(difference, 360 - difference) / HUE_SECTOR

        costs[index] = int((((luma - REFERENCE_LUMAS[index]) / 48) ** 2 + 4 * sectors_off ** 2) * 1000)

    limit = min(costs.values()) + 16000
    return {index: cost for index, cost in costs.items() if cost <= limit}


def match_to_vic2(palette):
    """{RGB: VIC-II index}, fewest shared indices first, then the lowest cost"""
    share_penalty = 1 << 24

    colors = []
    positions = {}
    for rgb in palette:
        same = next((i for i, other in enumerate(colors) if all(abs(a - b) <= 8 for a, b in zip(rgb, other))), len(colors))
        if same == len(colors):
            colors.append(rgb)
        positions[rgb] = same

    # Cheapest assignment so far per set of used indices
    best = {0: (0, ())}
    for rgb in colors:
        costs = match_costs(rgb)
        extended = {}
        for used, (total, chosen) in best.items():
            for index, cost in costs.items():
                candidate = total + cost + (share_penalty if used >> index & 1 else 0)
                key = used | 1 << index
                if key not in extended or candidate < extended[key][0]:
                    extended[key] = candidate, chosen + (index,)
        best = extended

    chosen = min(best.values())[1]
    return {rgb: chosen[position] for rgb, position in positions.items()}


def hints_of(path):
    """The letters after the last #, as in ImageUtils.cpp"""
    return path.stem.rpartition("#")[2].upper() if "#" in path.stem else ""


def title_screen(game):
    """The screenshot the app shows first"""
    folder, name = (SCREENSHOTS / game).parent, Path(game).name
    pattern = re.compile(re.escape(name) + r"_\d\d(#.*)?", re.IGNORECASE)
    screenshots = sorted(path for path in folder.glob("*.png") if pattern.fullmatch(path.stem))
    if not screenshots:
        fail(f"no screenshots of {game}")

    return next((path for path in screenshots if "L" in hints_of(path)), screenshots[0])


class Screenshot:
    """Color index per pixel with border, and what the hints say about the machine"""

    def __init__(self, path):
        hints = hints_of(path)
        self.first_luma = "Y" in hints
        self.is_ntsc = "N" in hints
        self.indices = load_indices(path, border=re.sub("[YNLI]", "", hints)[:1])


def load_indices(path, border):
    width, height, pixels = load_picture(path)
    if (width, height) != (SCREEN_W, SCREEN_H):
        fail(f"{path.name} is {width}x{height}, not {SCREEN_W}x{SCREEN_H}")

    colors = [tuple(pixels[i:i + 3]) for i in range(0, len(pixels), 4)]
    palette = list(dict.fromkeys(colors))
    if len(palette) > 16:
        fail(f"{path.name} has {len(palette)} colors")

    to_index = match_to_vic2(palette)
    frame = bytearray([int(border or "0", 16)]) * (FRAME_W * FRAME_H)
    for y in range(SCREEN_H):
        start = (y + BORDER_Y) * FRAME_W + BORDER_X
        frame[start:start + SCREEN_W] = bytes(to_index[rgb] for rgb in colors[y * SCREEN_W:(y + 1) * SCREEN_W])

    return bytes(frame)


def signal_palette(screenshot):
    """YUV for PAL, YIQ for NTSC"""
    values = []
    for first, revised, sector in VIC2_COLORS:
        chroma = 100 / 256 if sector else 0
        values.append((first if screenshot.first_luma else revised) / 32)
        if screenshot.is_ntsc:
            angle = math.radians(chroma_angle(sector) - 33)
            values += math.sin(angle) * chroma, math.cos(angle) * chroma
        else:
            angle = math.radians(chroma_angle(sector))
            values += math.cos(angle) * chroma, math.sin(angle) * chroma

    return Texture(16, 1, GL_RGB32F).upload(GL_RGB, GL_FLOAT, (FLOAT * len(values))(*values))


# ----------------------------------------------------------------------------
# CRT emulation
# ----------------------------------------------------------------------------

def neutral_lut():
    # The C1702 Bedroom overlay keeps its colors at any time of day
    lut = Texture(2, 2)
    lut.type = GL_TEXTURE_3D
    values = [float(v) for z in (0, 1) for y in (0, 1) for x in (0, 1) for v in (x, y, z)]
    gl.BindTexture(GL_TEXTURE_3D, lut.id)
    gl.TexImage3D(GL_TEXTURE_3D, 0, GL_RGB8, 2, 2, 2, 0, GL_RGB, GL_FLOAT, (FLOAT * len(values))(*values))
    return lut


class Monitor:
    """The C1702 Bedroom overlay, numbers from its profile.yml"""

    ZOOM = 0.5
    SCREEN_ZOOM = 1.005
    SCREEN_SHIFT_Y = -0.007

    def __init__(self):
        self.width, self.height, pixels = load_picture(OVERLAY / "overlay.png")
        self.pixels = premultiplied(pixels)
        self.texture = to_texture(self.width, self.height, self.pixels)
        self.bezel, self.bezel_rect = self.load_part("bezel.png", with_overlay=True)
        self.lights, self.lights_rect = self.load_part("lights.png", margin=30)
        self.hole = self.find_hole()

    def load_part(self, name, margin=0, with_overlay=False):
        width, height, pixels = load_picture(OVERLAY / name)
        pixels = premultiplied(pixels)

        x, y, w, h = alpha_bounds(width, height, pixels, lambda alpha: alpha > 0)
        left, top = max(0, x - margin), max(0, y - margin)
        right, bottom = min(width, x + w + margin), min(height, y + h + margin)

        part = bytearray()
        for row in range(top, bottom):
            start, end = (row * width + left) * 4, (row * width + right) * 4
            line = pixels[start:end]
            if with_overlay:
                line = bytes((color * line[i | 3] + 127) // 255 for i, color in enumerate(self.pixels[start:end]))
            part += line

        rect = left, top, right - left, bottom - top
        return to_texture(rect[2], rect[3], bytes(part)), rect

    def find_hole(self):
        """The screen opening, widened to the tube's shape, as (center x, center y, width, height)"""
        x, y, w, h = alpha_bounds(self.width, self.height, self.pixels, lambda alpha: alpha < 255)
        center = x + w / 2, y + h / 2

        ratio = FRAME_W * TRUE_PAL_X / FRAME_H
        if w / h < ratio:
            w = h * ratio
        else:
            h = w / ratio
        return *center, w + 2 * ratio, h + 2

    def layout(self, width, height):
        """A function from overlay to output rectangles, and the tube's rectangle"""
        x, y, w, h = self.hole

        def fit(rect):
            scale = min(width / rect[2], height / rect[3])
            return scale, width / 2 - (rect[0] + rect[2] / 2) * scale, height / 2 - (rect[1] + rect[3] / 2) * scale

        room = fit((0, 0, self.width, self.height))
        screen = fit((x - w / 2, y - h / 2, w, h))
        scale, shift_x, shift_y = (a + (b - a) * self.ZOOM for a, b in zip(room, screen))

        def place(rect):
            return rect[0] * scale + shift_x, rect[1] * scale + shift_y, rect[2] * scale, rect[3] * scale

        tube_w, tube_h = w * self.SCREEN_ZOOM, h * self.SCREEN_ZOOM
        return place, place((x - tube_w / 2, y - tube_h / 2 + h * self.SCREEN_SHIFT_Y, tube_w, tube_h))


class CRT:
    def __init__(self):
        flat, lut = "sampler2D", "sampler3D"

        self.encoder = Pass("encoder-c64", ("usampler2D", flat))
        self.decoder_pal = Pass("decoder-pal", (flat,))
        self.decoder_ntsc = Pass("decoder-ntsc", (flat,))
        self.bloom = Pass("crt-calc-bloom", (flat, flat))
        self.simulation = Pass("crt-simulation", (flat, flat, flat, flat))
        self.adjacent = Pass("crt-adjacent-excitation", (flat,))
        self.halation = Pass("crt-halation", (flat,))
        self.curved = Pass("crt-curved", (flat, flat, flat, flat))
        self.overlay = Pass("overlay", (flat, lut, lut))
        self.bezel = Pass("crt-bezel-reflections", (flat, flat, lut, lut))
        self.lights = Pass("lights", (flat,))
        self.overlay_bloom = Pass("overlay-dust-layer", (flat, flat, lut, lut))

        self.mask = to_texture(*load_picture(CRT_DATA / "CRT Masks" / "Slot Mask.png"))
        self.glass = to_texture(*load_picture(CRT_DATA / "reflections.png"))
        self.black = Texture(1, 1).upload(GL_RGBA, GL_UNSIGNED_BYTE, bytes(4))
        self.lut = neutral_lut()
        self.monitor = Monitor()

    def render(self, screenshot, size, with_monitor):
        out = Texture(*size)

        if with_monitor:
            place, tube = self.monitor.layout(*size)
            background = 0.0, 0.0, 0.0
        else:
            tube = 0, 0, *size
            background = PAGE_BACKGROUND

        picture, time, used = self.render_tube(screenshot, line_pixels=tube[3] / FRAME_H)

        out.clear(background)
        self.curved.draw(out, (Channel(picture, wrap=GL_CLAMP_TO_BORDER), Channel(self.glass, linear=False), Channel(self.black), Channel(self.black)),
                         tube, iTime=time, crtSource=0, crtReflection=0.25, crtVignette=0.5, crtAmbient=0.5, crtCurve=0.25,
                         crtRotation=0.0, crtAspect=tube[2] / tube[3], backCol=background)
        if with_monitor:
            self.draw_monitor(out, picture, place, time)

        pixels = ctypes.create_string_buffer(size[0] * size[1] * 4)
        out.bind_as_target()
        gl.ReadPixels(0, 0, *size, GL_RGBA, GL_UNSIGNED_BYTE, pixels)

        if error := gl.GetError():
            fail(f"OpenGL error {error:#x}")

        for texture in (out, *used):
            texture.release()

        return *size, flipped(*size, pixels.raw)

    def render_tube(self, screenshot, line_pixels):
        """The lit tube before the glass, the time of its frame and all textures used"""
        scaled = FRAME_W * TUBE_SCALE, FRAME_H * TUBE_SCALE

        source = Texture(FRAME_W, FRAME_H, GL_R8UI).upload(GL_RED_INTEGER, GL_UNSIGNED_BYTE, screenshot.indices)
        palette = signal_palette(screenshot)
        yuv = Texture(FRAME_W, FRAME_H)
        rgb = Texture(FRAME_W, FRAME_H, mipmaps=True)
        current = [Texture(1, 1, GL_R32F) for _ in range(2)]
        phosphor = [Texture(*scaled, GL_RGBA16F, True) for _ in range(2)]
        excited = Texture(*scaled, GL_RGBA16F, True)
        picture = Texture(*scaled, GL_RGBA16F, True)

        # The first frame reads these before anything was drawn
        for texture in current + phosphor:
            texture.bind_as_target()

        if screenshot.is_ntsc:
            decoder, refresh_rate, overscan_y = self.decoder_ntsc, NTSC_HZ, 0.965 * 0.8825
            brightness_contrast_saturation = -0.075, 1.08, 0.44
        else:
            decoder, refresh_rate, overscan_y = self.decoder_pal, PAL_HZ, 0.965
            brightness_contrast_saturation = 0.025, 1.08, 0.495

        frame_time = 1 / refresh_rate
        time = 100.0
        decay = tuple(2 ** (-factor * 6.4 * frame_time) for factor in (18, 17, 20))

        for frame in range(FRAMES):
            time += frame_time
            previous, new = frame & 1, (frame + 1) & 1

            self.encoder.draw(yuv, (Channel(source, False, GL_REPEAT), Channel(palette, False)), encPaletteY=0.0, decJailbars=0.5)

            decoder.draw(rgb, (Channel(yuv),), iTime=time,
                         encBrightnessContrastSaturation=brightness_contrast_saturation, encTintGains=(1.0, 1.0, 1.0),
                         decSharpening=0.3, decLumablur=0.5, decChromablur=0.5, decCrosstalk=0.2, decCrossColor=0.5,
                         decPhase=22.5, decPALDelayLine=0.9, decDrift=0.2, decNoise=0.1)

            self.bloom.draw(current[new], (Channel(current[previous], False), Channel(rgb)), deltaTime=frame_time)

            self.simulation.draw(phosphor[new], (Channel(rgb), Channel(self.mask, wrap=GL_REPEAT), Channel(phosphor[previous]), Channel(current[new])),
                                 iTime=time, crtLinePixels=line_pixels, u_decayFactor=decay, u_phosphorFlicker=0.0, crtOverscan=(0.965, overscan_y), crtRefreshRate=refresh_rate,
                                 crtBleed=0.2, crtRedOffset=(-1.0, 0.0), crtGreenOffset=(0.75, -0.75), crtBlueOffset=(0.75, 0.75),
                                 crtHoffset=0.5, crtConvergence=0.2, crtScanlines=0.35, crtBloomExpansion=0.5, crtMask=0.25)

        self.adjacent.draw(excited, (Channel(phosphor[new], wrap=GL_CLAMP_TO_BORDER),), crtAdjacent=0.5)
        self.halation.draw(picture, (Channel(excited, wrap=GL_CLAMP_TO_BORDER),), crtHalation=0.5)

        return picture, time, (source, palette, yuv, rgb, *current, *phosphor, excited, picture)

    def draw_monitor(self, out, picture, place, time):
        monitor, lut, black = self.monitor, Channel(self.lut), Channel(self.black)
        room = place((0, 0, monitor.width, monitor.height))

        # Default preferences times the multipliers in profile.yml
        self.overlay.draw(out, (Channel(monitor.texture), lut, lut), room, GL_ONE_MINUS_SRC_ALPHA, iTime=time,
                          ovlShadow=0.75 * 0.4, ovlShadowOffset=(0.03, 0.01), ovlShadowBlur=5.0,
                          ovlChromaticAberration=0.5, ovlGrain=0.5 * 1.5, lutBlend=0.0)
        self.bezel.draw(out, (Channel(picture, wrap=GL_MIRRORED_REPEAT), Channel(monitor.bezel), lut, lut),
                        place(monitor.bezel_rect), GL_ONE_MINUS_SRC_ALPHA, iTime=time,
                        rflLevel=0.66 * 0.3, rflZoom=(1.15, 1.61), rflShift=(0.0, -0.22), rflRadius=20, crtCurve=0.25, lutBlend=0.0)
        self.lights.draw(out, (Channel(monitor.lights),), place(monitor.lights_rect), GL_ONE, ovlBloom=0.5 * 0.5)
        self.overlay_bloom.draw(out, (black, Channel(monitor.texture), lut, lut), room, GL_ONE, ovlBloom=0.5 * 2.0, ovlDust=0.0, lutBlend=0.0)


def file_name(game):
    return Path(game).name.replace("_", "-")


def write_list():
    titles = [{"file": file_name(game), "title": title, "composer": composer} for game, title, composer in TITLES]
    lines = ",\n".join("  " + json.dumps(title, ensure_ascii=False) for title in titles)
    text = f"// Written by Tools/render_website_titles.py\nvar crtTitles = [\n{lines}\n];\n"
    (OUTPUT / "titles.js").write_text(text, encoding="utf-8", newline="\n")


def main():
    wanted = sys.argv[1:]
    games = [game for game, _, _ in TITLES if not wanted or Path(game).name in wanted]
    if unknown := set(wanted) - {Path(game).name for game in games}:
        fail(f"not in TITLES: {', '.join(sorted(unknown))}")

    screens = [title_screen(game) for game in games]

    OUTPUT.mkdir(exist_ok=True)
    write_list()
    crt = CRT()

    # OpenGL stays on this thread, only the encoding is spread out
    with ThreadPoolExecutor(8) as encoders:
        jobs = []
        for game, path in zip(games, screens):
            screenshot = Screenshot(path)
            output = OUTPUT / file_name(game)

            jobs.append(encoders.submit(save_picture, f"{output}.webp", *crt.render(screenshot, MONITOR_SIZE, with_monitor=True), quality=80))
            jobs.append(encoders.submit(save_picture, f"{output}-small.webp", *crt.render(screenshot, TUBE_SIZE, with_monitor=False), quality=84))
            print(path.stem)

        for job in jobs:
            job.result()


if __name__ == "__main__":
    main()

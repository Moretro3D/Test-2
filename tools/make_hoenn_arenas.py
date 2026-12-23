"""Calcule les huit decors d'arene de Hoenn puis les convertit en pixel art.
Ordre : Roche, Combat, Electrik, Feu, Normal, Vol, Psy, Eau.
Usage : make_hoenn_arenas.py [numeros...] (sans argument : les huit)."""
import subprocess
import sys
import tempfile
from pathlib import Path
import cv2
import numpy as np

HERE = Path(__file__).resolve().parent
OUT = HERE.parent / 'assets/design/hoenn-arenes.png'
S, COLORS = 233, 180
BAYER = np.tile(np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], np.float32) / 16 - .47, (59, 59))[:S, :S, None]


def pixel_art(rgb):
    im = rgb.astype(np.float32); im = im + .4 * (im - cv2.GaussianBlur(im, (0, 0), 1.0))   # pixels plus francs
    lab = cv2.cvtColor((im.clip(0, 255) / 255).astype(np.float32), cv2.COLOR_RGB2LAB)
    cv2.setRNGSeed(7)
    _, _, pal = cv2.kmeans(lab.reshape(-1, 3), COLORS, None, (3, 24, .4), 1, cv2.KMEANS_PP_CENTERS)
    d = lab + BAYER * np.array([.7, 0, 0], np.float32)
    idx = np.argmin(((d[:, :, None] - pal[None, None])**2).sum(-1), -1)
    return (cv2.cvtColor(pal[None].astype(np.float32), cv2.COLOR_LAB2RGB)[0][idx] * 255).clip(0, 255).round().astype(np.uint8)


if __name__ == '__main__':
    todo = [int(a) for a in sys.argv[1:]] or range(8)
    sheet = cv2.imread(str(OUT))[..., ::-1].copy() if OUT.exists() else np.zeros((S, 8 * S, 3), np.uint8)
    with tempfile.TemporaryDirectory() as tmp:
        exe = f'{tmp}/scenes'
        subprocess.run(['g++', '-std=c++17', '-O3', '-march=native', '-ffast-math', '-pthread', str(HERE / 'hoenn_scenes/scenes.cpp'), '-o', exe], check=True)
        for i in todo:
            subprocess.run([exe, str(i), f'{tmp}/s.raw'], check=True)
            sheet[:, i * S:(i + 1) * S] = pixel_art(np.fromfile(f'{tmp}/s.raw', np.uint8).reshape(S, S, 3))
    cv2.imwrite(str(OUT), sheet[..., ::-1])

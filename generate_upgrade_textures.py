# -*- coding: utf-8 -*-
"""スキル強化のカード画像・レベル表示の数字などを作るスクリプト（ゲーム実行時には不要）

使い方: python tools/generate_upgrade_textures.py [--font フォントのパス] [--out 出力先フォルダ]
必要: Pillow (pip install pillow)
出力先の upgrade フォルダを、プロジェクトの Resources フォルダに入れて使う。
"""
import argparse
import os
from PIL import Image, ImageDraw, ImageFont

CARD_W, CARD_H = 280, 340

# カテゴリごとの帯の色（SkillHud のアイコンの色にそろえる）
CATEGORY = {
    "basic":  ("通常攻撃",   (120, 170, 255)),
    "q":      ("Q  火炎放射", (255, 140, 26)),
    "e":      ("E  火炎球",   (230, 40, 13)),
    "r":      ("R  炎の円",   (255, 217, 51)),
    "status": ("ステータス", (90, 200, 110)),
}

# ファイル名, カテゴリ, タイトル, 説明（\n で改行）。並びは SkillUpgrade.h の UpgradeId と同じ
CARDS = [
    ("card_bullet_multi",     "basic",  "弾数アップ",     "通常攻撃の弾が\n1発増え、扇状に\n広がって飛ぶ"),
    ("card_bullet_rapid",     "basic",  "連射速度アップ", "通常攻撃の連射が\n速くなる"),
    ("card_bullet_power",     "basic",  "弾の威力アップ", "通常攻撃の\nダメージ +4"),
    ("card_flame_power",      "q",      "炎の勢いアップ", "火炎放射の\n届く距離 +1マス\nダメージ +1"),
    ("card_flame_efficiency", "q",      "燃費アップ",     "火炎放射の\nMP消費 -20%"),
    ("card_fireball_power",   "e",      "大爆発",         "火炎球の爆発範囲が\n広がり\nダメージ +15"),
    ("card_fireball_multi",   "e",      "三連火炎球",     "火炎球を3方向に\n同時に発射する"),
    ("card_firering_power",   "r",      "炎の円 拡大",    "炎の円の\n半径 +1マス\nダメージ +3"),
    ("card_firering_quick",   "r",      "炎の円 持続",    "クールダウン -25%\n炎が残る時間 +1秒"),
    ("card_max_hp",           "status", "体力アップ",     "最大HP +25\n（強化時に25回復）"),
    ("card_max_mp",           "status", "魔力アップ",     "最大MP +25\nMPの回復速度 +30%"),
    ("card_move_speed",       "status", "移動速度アップ", "移動の速さ +10%"),
]

FONT_CANDIDATES = [
    "C:/Windows/Fonts/meiryob.ttc",
    "C:/Windows/Fonts/meiryo.ttc",
    "C:/Windows/Fonts/YuGothB.ttc",
    "C:/Windows/Fonts/msgothic.ttc",
    "/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf",
    "/usr/share/fonts/truetype/fonts-japanese-gothic.ttf",
]


def find_font(path):
    if path:
        return path
    for candidate in FONT_CANDIDATES:
        if os.path.exists(candidate):
            return candidate
    raise SystemExit("日本語フォントが見つかりません。--font でフォントのパスを指定してください")


def centered_text(draw, y, text, font, fill, width, stroke=0, stroke_fill=(0, 0, 0)):
    """横中央に1行描く。描いた行の高さを返す"""
    box = draw.textbbox((0, 0), text, font=font, stroke_width=stroke)
    w, h = box[2] - box[0], box[3] - box[1]
    draw.text(((width - w) / 2 - box[0], y - box[1]), text, font=font, fill=fill, stroke_width=stroke, stroke_fill=stroke_fill)
    return h


def make_card(font_path, category, title, desc):
    label, color = CATEGORY[category]
    img = Image.new("RGBA", (CARD_W, CARD_H), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # 本体
    d.rounded_rectangle((0, 0, CARD_W - 1, CARD_H - 1), radius=14, fill=(32, 26, 24, 240))
    # 上の帯（カテゴリ）
    d.rounded_rectangle((0, 0, CARD_W - 1, 52), radius=14, fill=color + (255,))
    d.rectangle((0, 30, CARD_W - 1, 52), fill=color + (255,))
    centered_text(d, 14, label, ImageFont.truetype(font_path, 22), (20, 16, 14), CARD_W)
    # タイトル
    centered_text(d, 78, title, ImageFont.truetype(font_path, 28), (255, 255, 255), CARD_W, stroke=1, stroke_fill=(255, 255, 255))
    # 区切り線
    d.line((30, 124, CARD_W - 30, 124), fill=color + (200,), width=2)
    # 説明
    desc_font = ImageFont.truetype(font_path, 20)
    y = 146
    for line in desc.split("\n"):
        centered_text(d, y, line, desc_font, (230, 225, 215), CARD_W)
        y += 32
    # 強化段階の表示欄（四角はゲーム側で描く）
    centered_text(d, 274, "強化段階", ImageFont.truetype(font_path, 14), (170, 160, 150), CARD_W)
    return img


def make_text_image(font_path, size, text, font_size, fill, stroke=3):
    img = Image.new("RGBA", size, (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    font = ImageFont.truetype(font_path, font_size)
    box = d.textbbox((0, 0), text, font=font, stroke_width=stroke)
    w, h = box[2] - box[0], box[3] - box[1]
    d.text(((size[0] - w) / 2 - box[0], (size[1] - h) / 2 - box[1]), text, font=font, fill=fill, stroke_width=stroke, stroke_fill=(20, 12, 8))
    return img


def make_header(font_path):
    img = Image.new("RGBA", (640, 100), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    centered_text(d, 4, "LEVEL UP!", ImageFont.truetype(font_path, 52), (255, 210, 60), 640, stroke=4, stroke_fill=(60, 30, 0))
    centered_text(d, 70, "強化を1つ選んでください（クリック / 1・2・3キー）", ImageFont.truetype(font_path, 20), (255, 255, 255), 640, stroke=2, stroke_fill=(0, 0, 0))
    return img


def make_key(font_path, number):
    img = Image.new("RGBA", (40, 40), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((1, 1, 38, 38), radius=8, fill=(40, 34, 30, 230), outline=(230, 200, 140, 255), width=2)
    centered_text(d, 9, str(number), ImageFont.truetype(font_path, 22), (255, 255, 255), 40)
    return img


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--font", default=None)
    parser.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "upgrade"))
    args = parser.parse_args()

    font_path = find_font(args.font)
    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)

    for name, category, title, desc in CARDS:
        make_card(font_path, category, title, desc).save(os.path.join(out, name + ".png"))
    make_header(font_path).save(os.path.join(out, "levelup.png"))
    for i in range(1, 4):
        make_key(font_path, i).save(os.path.join(out, f"key_{i}.png"))
    make_text_image(font_path, (40, 32), "Lv", 24, (255, 230, 120)).save(os.path.join(out, "lv.png"))
    for n in range(10):
        make_text_image(font_path, (22, 32), str(n), 28, (255, 255, 255)).save(os.path.join(out, f"num_{n}.png"))
    print("written to", out)


if __name__ == "__main__":
    main()

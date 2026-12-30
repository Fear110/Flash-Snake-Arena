"""V10.1. World coordinates are (x, -y, z) in metres."""
from pathlib import Path
from math import floor
ROOT = Path(__file__).resolve().parent
MEETS = {k:ROOT.parents[1]/'replays' for k in ['国内','全球']}
INDEX = ROOT.parent/'themes'
PREFIX = 'ARENA10-'
PITCH_MM, RIM_MM, FLAT_MM, BEVEL_MM, SEA_MM = 1000, 998, 972, 13, -640
HEIGHT_MM = (0, 14, 26, 14, 0, -16, 0, 0)
APPLE_PIXEL_MM = (46,46,45)
SEA = SEA_MM/PITCH_MM
DIRECTION = 'URDL'
SAMPLE = {'duel_meadow':481, 'field_meadow':10800, 'duel_snow':6841,
          'field_snow':11781, 'duel_inferno':3421, 'field_inferno':11021}

def level(x,y):
    return HEIGHT_MM[(floor(x+.5)+2*floor(y+.5))//3%len(HEIGHT_MM)]/PITCH_MM

def cells(rows, bit='1'):
    return frozenset((x,y) for y,row in enumerate(rows) for x,v in enumerate(row) if v==bit)

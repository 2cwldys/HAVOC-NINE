"""h9wm: the H9 Weapon Model Maker on the command line.  py -3 h9wm.py make rifle.fbx --family ak47 --name rifle --out D:\\models"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

if __name__ == "__main__":
    from core.cli import main
    sys.exit(main())

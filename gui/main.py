import sys
import os

# Add parent directory to path so gui can be imported
sys.path.append(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from gui.app import run_app

if __name__ == "__main__":
    run_app()

import os
import pandas as pd
from typing import Optional

class ExportManager:
    def __init__(self, output_dir="outputs"):
        self.output_dir = output_dir
        if not os.path.exists(self.output_dir):
            os.makedirs(self.output_dir)

    def export_csv(self, df: pd.DataFrame, filename: str) -> bool:
        if not filename.endswith('.csv'):
            filename += '.csv'
        filepath = os.path.join(self.output_dir, filename)
        try:
            df.to_csv(filepath, index=False)
            return True
        except Exception as e:
            print(f"Error exporting CSV: {e}")
            return False

    def export_figure(self, fig, filename: str, dpi: int = 300) -> bool:
        """Exports a Matplotlib figure to PNG or PDF based on extension."""
        filepath = os.path.join(self.output_dir, filename)
        try:
            fig.savefig(filepath, dpi=dpi, bbox_inches='tight')
            return True
        except Exception as e:
            print(f"Error exporting figure: {e}")
            return False

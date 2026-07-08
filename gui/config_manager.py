import json
import os
from typing import Dict, Any

class ConfigManager:
    def __init__(self, config_dir="configs"):
        self.config_dir = config_dir
        if not os.path.exists(self.config_dir):
            os.makedirs(self.config_dir)

    def save_config(self, filename: str, config: Dict[str, Any]) -> bool:
        """Saves a configuration dictionary to a JSON file."""
        if not filename.endswith('.json'):
            filename += '.json'
        filepath = os.path.join(self.config_dir, filename)
        try:
            with open(filepath, 'w') as f:
                json.dump(config, f, indent=4)
            return True
        except Exception as e:
            print(f"Error saving config: {e}")
            return False

    def load_config(self, filename: str) -> Dict[str, Any]:
        """Loads a configuration dictionary from a JSON file."""
        if not filename.endswith('.json'):
            filename += '.json'
        filepath = os.path.join(self.config_dir, filename)
        try:
            with open(filepath, 'r') as f:
                return json.load(f)
        except Exception as e:
            print(f"Error loading config: {e}")
            return {}

    def list_configs(self) -> list:
        """Lists all saved configuration files."""
        if not os.path.exists(self.config_dir):
            return []
        return [f for f in os.listdir(self.config_dir) if f.endswith('.json')]

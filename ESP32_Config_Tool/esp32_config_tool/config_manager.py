"""Configuration collection, save, and load utilities."""

import json


def collect_config(main_tab, wifi_tab, data_records):
    """Gather all UI values into a single configuration dict."""
    return {
        "slave_id": main_tab.slave_id,
        "coils": main_tab.coils,
        "alerts": main_tab.alerts,
        "holdings": {
            "ints": main_tab.holding_ints,
            "floats": main_tab.holding_floats,
            "double_ints": main_tab.holding_double_ints,
        },
        "inputs": {
            "ints": main_tab.input_ints,
            "floats": main_tab.input_floats,
            "double_ints": main_tab.input_double_ints,
        },
        "wifi": {
            "ssid": wifi_tab.ssid,
            "password": wifi_tab.password,
        },
        "data": data_records,
    }


def save_config(config, file_path):
    """Write configuration dict to a JSON file."""
    with open(file_path, "w") as f:
        json.dump(config, f, indent=2)


def load_config(file_path):
    """Read configuration dict from a JSON file."""
    with open(file_path, "r") as f:
        return json.load(f)

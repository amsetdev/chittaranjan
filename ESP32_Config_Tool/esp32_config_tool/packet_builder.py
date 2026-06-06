"""Pure-function packet builder for ESP32 serial transmission."""


def create_data_packets(data_dict, max_records_per_packet=10):
    """Split a configuration dict into config + data chunks + end packets.

    Args:
        data_dict: Dict with keys slave_id, coils, alerts, holdings, inputs, wifi, data.
        max_records_per_packet: How many data records per data packet.

    Returns:
        List of packet dicts ready to be queued on SerialMonitorThread.
    """
    packets = []

    slave_id = data_dict.get("slave_id", 0)
    coils = data_dict.get("coils", 0)
    alerts = data_dict.get("alerts", 0)
    holdings = data_dict.get("holdings", {})
    inputs = data_dict.get("inputs", {})
    wifi_config = data_dict.get("wifi", {})
    data_records = data_dict.get("data", [])

    total_records = len(data_records)
    num_data_packets = max(1, (total_records + max_records_per_packet - 1) // max_records_per_packet) if total_records else 0
    total_packet_count = num_data_packets + 2  # config + data chunks + end

    # 1. Configuration packet
    config_packet = {
        "packet_type": "config",
        "packet_number": 1,
        "total_packets": total_packet_count,
        "slave_id": slave_id,
        "coils": coils,
        "alerts": alerts,
        "holdings": holdings,
        "inputs": inputs,
        "wifi": wifi_config,
        "total_records": total_records,
        "num_data_packets": num_data_packets,
    }
    packets.append(config_packet)

    # 2. Data packets
    for i in range(num_data_packets):
        start_idx = i * max_records_per_packet
        end_idx = min((i + 1) * max_records_per_packet, total_records)
        chunk = data_records[start_idx:end_idx]

        data_packet = {
            "packet_type": "data",
            "packet_number": i + 2,
            "total_packets": total_packet_count,
            "chunk_index": i,
            "total_chunks": num_data_packets,
            "start_idx": start_idx,
            "end_idx": end_idx,
            "record_count": len(chunk),
            "data": chunk,
        }
        packets.append(data_packet)

    # 3. End marker packet
    end_packet = {
        "packet_type": "end",
        "packet_number": total_packet_count,
        "total_packets": total_packet_count,
        "message": "TRANSMISSION_COMPLETE",
        "total_records_sent": total_records,
        "total_packets_sent": total_packet_count,
    }
    packets.append(end_packet)

    return packets

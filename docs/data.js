window.KVLOG_DATA = {
  "engines": [
    {
      "engine": "Bitcask",
      "put_ops_s": "73943.4",
      "get_hit_ops_s": "188266.3",
      "get_miss_ops_s": "19656019.7",
      "scan_ms": "1.528",
      "bytes_before_compact": "518400",
      "bytes_after_compact": "172800",
      "write_amp": "1.477",
      "bloom_skips": "0",
      "disk_reads_miss": "0"
    },
    {
      "engine": "LSM_NoBloom",
      "put_ops_s": "1851.0",
      "get_hit_ops_s": "1822.9",
      "get_miss_ops_s": "7174887.9",
      "scan_ms": "2.370",
      "bytes_before_compact": "238941",
      "bytes_after_compact": "166800",
      "write_amp": "3.532",
      "bloom_skips": "0",
      "disk_reads_miss": "0"
    },
    {
      "engine": "LSM_Bloom10",
      "put_ops_s": "1780.9",
      "get_hit_ops_s": "5558.5",
      "get_miss_ops_s": "13355592.7",
      "scan_ms": "1.838",
      "bytes_before_compact": "238941",
      "bytes_after_compact": "166800",
      "write_amp": "3.532",
      "bloom_skips": "0",
      "disk_reads_miss": "0"
    }
  ],
  "bloom": [
    {
      "bits_per_key": "2",
      "hash_count": "1",
      "measured_fpr": "0.39590",
      "theoretical_fpr": "0.39347",
      "filter_bytes": "1000"
    },
    {
      "bits_per_key": "4",
      "hash_count": "3",
      "measured_fpr": "0.15340",
      "theoretical_fpr": "0.14689",
      "filter_bytes": "2000"
    },
    {
      "bits_per_key": "6",
      "hash_count": "4",
      "measured_fpr": "0.05400",
      "theoretical_fpr": "0.05606",
      "filter_bytes": "3000"
    },
    {
      "bits_per_key": "8",
      "hash_count": "6",
      "measured_fpr": "0.02100",
      "theoretical_fpr": "0.02158",
      "filter_bytes": "4000"
    },
    {
      "bits_per_key": "10",
      "hash_count": "7",
      "measured_fpr": "0.00900",
      "theoretical_fpr": "0.00819",
      "filter_bytes": "5000"
    },
    {
      "bits_per_key": "12",
      "hash_count": "8",
      "measured_fpr": "0.00330",
      "theoretical_fpr": "0.00314",
      "filter_bytes": "6000"
    },
    {
      "bits_per_key": "16",
      "hash_count": "11",
      "measured_fpr": "0.00070",
      "theoretical_fpr": "0.00046",
      "filter_bytes": "8000"
    }
  ]
};

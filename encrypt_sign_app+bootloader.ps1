# Define key and file paths
$flashEncKey = "my_flash_encryption_key.bin"
$secureBootKey = "secure_boot_signing_key.pem"
$buildDir = "build"
$appName = "mqtt_ssl"
$port = "COM19"  # Change this to your actual COM port if needed

# 1. Encrypt partition table
Write-Host "`n[1/7] Encrypting partition table..."
espsecure.py encrypt_flash_data `
    --keyfile $flashEncKey `
    --address 0x10000 `
    --output "partition-table-enc.bin" `
    "$buildDir/partition_table/partition-table.bin"

# 2. Sign bootloader
Write-Host "`n[2/7] Signing bootloader..."
espsecure.py sign_data `
    --version 2 `
    --keyfile $secureBootKey `
    --output "bootloader-signed.bin" `
    "$buildDir/bootloader/bootloader.bin"

# 3. Sign app binary
Write-Host "`n[3/7] Signing app binary..."
espsecure.py sign_data `
    --version 2 `
    --keyfile $secureBootKey `
    --output "$appName-signed.bin" `
    "$buildDir/$appName.bin"

# 4. Encrypt signed bootloader
Write-Host "`n[4/7] Encrypting signed bootloader..."
espsecure.py encrypt_flash_data `
    --keyfile $flashEncKey `
    --address 0x1000 `
    --output "bootloader-signed-enc.bin" `
    "bootloader-signed.bin"

# 5. Encrypt signed app binary
Write-Host "`n[5/7] Encrypting signed app binary..."
espsecure.py encrypt_flash_data `
    --keyfile $flashEncKey `
    --address 0x20000 `
    --output "$appName-signed-enc.bin" `
    "$appName-signed.bin"

# 6. Flash partition table and app binary
Write-Host "`n[6/7] Flashing encrypted binaries to device..."
esptool.py write_flash `
    0x1000  "bootloader-signed-enc.bin" `
    0x10000 "partition-table-enc.bin" `
    0x20000 "$appName-signed-enc.bin" `
    --force

# 7. Start monitor
Write-Host "`n[7/7] Starting serial monitor on $port..."
idf.py -p $port monitor

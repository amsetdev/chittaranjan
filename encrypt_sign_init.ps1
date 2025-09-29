# Define key and file paths
$flashEncKey = "my_flash_encryption_key.bin"
$secureBootKey = "secure_boot_signing_key.pem"
$buildDir = "build"
$appName = "mqtt_ssl"
$port = "COM11"  # Change this to your actual COM port if needed

# 1. Erase the flash memory
Write-Host "`n[0/18] Erasing flash memory..."
esptool.py --port $port erase_flash

# 2. Burn the Flash Encryption key into eFuse
Write-Host "`n[1/18] Burning Flash Encryption key into eFuse..."
espefuse.py --port $port burn_key flash_encryption my_flash_encryption_key.bin

# 3. Enable Flash Encryption in Release mode FLASH_CRYPT_CNT
Write-Host "`n[2/18] Enabling Flash Encryption in Release mode... (FLASH_CRYPT_CNT=127)"
espefuse.py --port $port --chip esp32 burn_efuse FLASH_CRYPT_CNT 127

# 4. Burn the FLASH_CRYPT_CONFIG  into eFuse
espefuse.py --port $port --chip esp32 burn_efuse FLASH_CRYPT_CONFIG 0xF

# 5. BURN DISABLE_DL_ENCRYPT
Write-Host "`n[3/18] Disabling download encryption..."
espefuse.py burn_efuse --port PORT DISABLE_DL_ENCRYPT 0x1

# 6. Burn DISABLE_DL_DECRYPT 
Write-Host "`n[4/18] Disabling download decryption..."
espefuse.py burn_efuse --port $port DISABLE_DL_DECRYPT 0x1

# 7. Burn DISABLE_DL_CACHE
Write-Host "`n[5/18] Disabling download cache..."
espefuse.py burn_efuse --port $port DISABLE_DL_CACHE 0x1

# 8. Burn JTAG_DISABLE
Write-Host "`n[6/18] Disabling JTAG..."
espefuse.py burn_efuse --port $port JTAG_DISABLE 0x1

# 9. Write protect security eFuses
Write-Host "`n[7/18] Writing security eFuses..."
espefuse.py --port $port write_protect_efuse DIS_CACHE

# 10. Burn the key digest in eFuse
Write-Host "`n[8/18] Burning key digest into eFuse..."
espefuse.py --port $port --chip esp32 burn_key secure_boot_v2 digest.bin

# 11.Enable Secure Boot v2
Write-Host "`n[9/18] Enabling Secure Boot v2..."
espefuse.py --port $port --chip esp32 burn_efuse ABS_DONE_1

# 12.  Writing read protection eFuses..
Write-Host "`n[10/18] Writing read protection eFuses..."
espefuse.py -p $port write_protect_efuse RD_DIS

# # 13. Disable UART ROM DL mode: If efuse not required on after this step. 
# Write-Host "`n[11/18] Disabling UART ROM download mode...\n
# NOTE : If efuse not required on after this step only then run next command."
# espefuse.py --port $port burn_efuse UART_DOWNLOAD_DIS

# 1. Encrypt partition table
Write-Host "`n[12/18] Encrypting partition table..."
espsecure.py encrypt_flash_data `
    --keyfile $flashEncKey `
    --address 0x10000 `
    --output "partition-table-enc.bin" `
    "$buildDir/partition_table/partition-table.bin"

# 2. Sign bootloader
Write-Host "`n[13/18] Signing bootloader..."
espsecure.py sign_data `
    --version 2 `
    --keyfile $secureBootKey `
    --output "bootloader-signed.bin" `
    "$buildDir/bootloader/bootloader.bin"

# 3. Sign app binary
Write-Host "`n[14/18] Signing app binary..."
espsecure.py sign_data `
    --version 2 `
    --keyfile $secureBootKey `
    --output "$appName-signed.bin" `
    "$buildDir/$appName.bin"

# 4. Encrypt signed bootloader
Write-Host "`n[15/18] Encrypting signed bootloader..."
espsecure.py encrypt_flash_data `
    --keyfile $flashEncKey `
    --address 0x1000 `
    --output "bootloader-signed-enc.bin" `
    "bootloader-signed.bin"

# 5. Encrypt signed app binary
Write-Host "`n[16/18] Encrypting signed app binary..."
espsecure.py encrypt_flash_data `
    --keyfile $flashEncKey `
    --address 0x20000 `
    --output "$appName-signed-enc.bin" `
    "$appName-signed.bin"

# 6. Flash partition table and app binary
Write-Host "`n[17/18] Flashing encrypted binaries to device..."
esptool.py write_flash `
    0x1000  "bootloader-signed-enc.bin" `
    0x10000 "partition-table-enc.bin" `
    0x20000 "$appName-signed-enc.bin" `
    --force

# 7. Start monitor
Write-Host "`n[18/18] Starting serial monitor on $port..."
idf.py -p $port monitor

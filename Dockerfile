# Use an official ESP-IDF Docker image
FROM espressif/idf:latest

# Set working directory
WORKDIR /project

# Copy your ESP32 project files
COPY . .

# Explicitly set IDF_PATH to the correct ESP-IDF installation directory
ENV IDF_PATH=/opt/esp/idf

# Use bash explicitly to source the script
RUN bash -c "source $IDF_PATH/export.sh"

# Default command to build the project
CMD ["/bin/bash", "-c", "source $IDF_PATH/export.sh && idf.py build"]

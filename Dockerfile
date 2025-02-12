# Use an official ESP-IDF Docker image
FROM espressif/idf:latest

# Set working directory
WORKDIR /project

# Copy your ESP32 project files
COPY . .

# Install project dependencies (if any)
RUN idf.py install

# Default command to build the project
CMD ["idf.py", "build"]

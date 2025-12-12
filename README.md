# Smart Locker System - Project Submission

This project implements a secure, connected smart locker system using an ESP32 microcontroller, an RFID reader for courier verification, a keypad for package pickup, and cloud integration for user notifications.

## 1. System Architecture and Cloud Integration

The system uses a robust, event-driven architecture to ensure users are notified immediately upon delivery. The core communication is handled by **MQTT (Message Queuing Telemetry Transport)**.

### Architecture Overview



* **Device Layer (ESP32):** Acts as an MQTT Client. Upon successful package delivery, the device formats the data (Flat # and Pickup Code) into a JSON payload.
* **Communication Layer (MQTT Broker):** The ESP32 publishes this payload to a secure MQTT Broker on a specific topic (e.g., `locker/delivery/101`).
* **Application Layer (Cloud Service):** A custom Cloud Service (e.g., a Webhook or serverless function) is subscribed to the topic. This service handles the database lookup (mapping Flat 101 to `samrudhi0909@gmail.com`) and then sends the final notification email to the user.

## 2. Notification Proof of Concept

This section demonstrates the functionality of the cloud notification feature, where a delivery to Flat **101** triggers the system to send the unique code **9691** to the recipient's email.

### Data Mapping Used for Demonstration
| Flat Number | Email Address | Pickup Code |
| :---------- | :------------ | :---------- |
| 101         | samrudhi0909@gmail.com | 9691        |

### System Log: Delivery and Cloud Publishing

Serial Monitor log proves the ESP32 successfully established a network connection and published the required data to the cloud service, which subsequently triggers the user email.


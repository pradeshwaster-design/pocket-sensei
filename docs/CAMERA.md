# Camera to OLED

The Camera tab converts a browser camera feed into 128x64 monochrome frames
and sends them to the device while streaming. The OLED displays the image
full-screen. Tap the device, select Stop camera, or leave the Camera tab to
stop. The device returns to the face if frames stop for eight seconds.
Timers continue running in the background. A ringing timer or alarm takes
priority. Frames are held in memory and are not saved to canvas slots.

## Open the camera

Browsers require HTTPS or localhost for camera access. The usual device
dashboard uses HTTP, so use the included local bridge from the repository root.
Keep the computer and Pocket Sensei on the same WiFi network.

    python tools/camera_bridge.py --device http://pocket-sensei.local

If the name does not resolve, use the IP shown in the device dashboard's
Settings tab, for example `--device http://192.168.1.42`.
Open `http://localhost:8766/`, select Camera and press Start camera. Allow
camera access when the browser asks. Stop with Ctrl+C when finished.
The bridge uses Python's standard library and runs on the computer.

## Controls

Choose threshold, ordered dots or error diffusion. Adjust the brightness
cutoff, mirror or invert the image, and select 2, 5 or 8 frames per second.
The default is 5 fps. Lower the frame rate if the device is slow to respond.
Camera access starts only after pressing Start camera. No audio is captured.

## Inspiration

[QBIT](https://github.com/SeanChangX/QBIT) demonstrates browser-to-OLED camera
streaming and dithering. Pocket Sensei uses its own browser conversion and
HTTP frame endpoint. QBIT's source is distributed under
[CC BY-NC-SA 4.0](https://github.com/SeanChangX/QBIT/blob/main/LICENSE).

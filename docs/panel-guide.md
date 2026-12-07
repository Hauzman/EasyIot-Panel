# Set up and use EasyIot-Panel

Use this guide once EasyIot-Panel firmware is installed on your SenseCAP
Indicator. Connect the panel and your EasyIot boards to the same local network.
For installation, see the [build and flash instructions](../README.md#build).

Have your Wi-Fi password and each board’s web interface login handy. The
screens below use sample networks and devices.

## Connect the panel to Wi-Fi

1. On **Network setup**, tap **Scan networks**.
2. Select your network and tap **Use selected network**. For a hidden network,
   go back and choose **Enter manually**.
3. Enter the Wi-Fi password. Close the keyboard with its checkmark and tap
   **Connect**. **Home** opens when the panel joins the network.

<img src="screenshots/available-networks.png" width="320" alt="Available Networks screen with a network selected above Use Selected Network">

If the screen shows **Phone Wi-Fi** and **Setup code**, you can set up Wi-Fi
from a phone. Join the displayed temporary network using the setup code.
If your phone reports that this network has no internet, stay connected to it
while you finish setup.
Open the setup page, or enter `http://192.168.4.1` in your browser if the page
doesn’t open automatically. Tap the search icon to pick your normal Wi-Fi
network, or type the network name. Enter its password and tap **Connect panel**.
Your phone may disconnect from the temporary network when the panel joins Wi-Fi.

To switch networks later, open **Menu → Settings → Wi-Fi → Scan networks**.

## Add a board and choose controls

1. From **Home**, open **Menu → Add board** and tap the board when it appears.

   <img src="screenshots/add-board.png" width="320" alt="Add Board tab listing a discovered EasyIot board">

2. Enter the username and password you use to open that board’s web interface
   in a browser. Tap **Connect**.

   <img src="screenshots/board-login.png" width="320" alt="Board login screen with empty local device username and password fields">

3. Tick the controls and supported sensors you want on **Home**, then tap
   **Save controls**. Each Wi-Fi profile has space for up to nine controls.

   <img src="screenshots/choose-controls.png" width="320" alt="Choose Controls screen with two controls checked above Save Controls">

4. The panel returns to **My boards**. Press **Back** to return to **Home** or
   use **Add board** again to set up another board.

If a board is missing, tap **Rescan**. Saved boards are listed under **My boards**.
For a board you can reach in a browser but can’t discover, use **Add board →
Manual**. Enter the board’s IPv4 address or hostname and HTTP port. The form
defaults to port `80`. Tap **Continue**, then enter its web interface login.

## Use and manage Home

- **Operate a device.** Tap its control once. The tile shows the last confirmed
  state until the board reports the result. Supported sensor tiles show readings.
- **Rearrange controls.** Open **Menu → Arrange controls**, drag a tile to a
  numbered slot, and tap **Save**. Dropping on an occupied slot swaps the tiles.
- **Change which controls appear.** Open **My boards**, tap the board, adjust
  the selection, and tap **Save controls**. The eye icon removes that board’s
  controls from Home while keeping its saved login. The trash icon removes the
  board and its login from the panel after confirmation.
- **Adjust the display.** Tap the sun or moon on **Home** to switch themes. Use
  **Settings → Display power** to set the screen timeout, or **Settings → Time**
  to set the timezone.

## If something goes wrong

| What you see | What to check |
| --- | --- |
| No boards found | Check that the panel is online and the board’s web interface opens from the same local network. Try **Rescan** or **Manual**. |
| Authentication failed | Check the local board username and password by signing in to its web interface. |
| A saved board is missing | Tap **Show offline saved** in **My boards**. When the panel reconnects to a saved Wi-Fi network, it loads that network’s Home layout. |
| A control is reconnecting or unavailable | Check that the board is powered and reachable. Open **Settings → Diagnostics** to see the last reported issue. |

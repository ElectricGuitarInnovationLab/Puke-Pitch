To set up a notary profile:
1) create an app-specific password (https://support.apple.com/en-au/102654) 
2) run this command with your Apple ID email, Apple Developer Team ID, and app-specific password:

xcrun notarytool store-credentials "puke-pitch" \
  --apple-id "your@appleid.email" \
  --team-id "YOURTEAMID" \
  --password "your-app-specific-password"
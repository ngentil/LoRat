#!/bin/sh
# The app's logic that has no Android in it, tested on the PC: home screen, menus, feature map, LoRat's pages. Needs java.
# Uses a small org.json stand-in and stand-ins for the Android-only classes (pctest/support, from Ratcomms' firmware tests).
set -e
command -v javac >/dev/null || { echo "This needs a Java JDK, version 17. On Ubuntu or Debian: sudo apt install openjdk-17-jdk-headless"; exit 1; }
cd "$(dirname "$0")"
A=../src/main/java/app/lorat
J=support/org/json
S=support/stub/app/lorat
rm -rf out
javac -d out $J/*.java $S/*.java ../src/product/java/app/lorat/Product.java $(cat sources.txt | sed "s|^|$A/|") *.java
for t in $(ls *Test.java | sed 's/.java$//'); do java -ea -cp out:../src/main/resources app.lorat.$t; done   # resources: presets.json, boards.json
echo "PC tests passed"

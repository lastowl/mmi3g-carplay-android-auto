set -e
mkdir -p /o/c /o/t; cd /w
javac -nowarn -XDignore.symbol.file -d /o/t tool/Patch.java 2>&1 | grep -v warning || true
javac -nowarn -source 1.3 -target 1.2 -bootclasspath out/lsd.jar -cp out/lsd.jar -d /o/c src/smartphone/Entry.java src/smartphone/Directions.java src/smartphone/Online.java src/smartphone/Wifi.java src/de/audi/tghu/media/app/SmartphoneAccess.java src/de/audi/tghu/tuner/app/SmartphoneTuner.java > /o/javac.txt 2>&1 || { cat /o/javac.txt; exit 1; }   # against the unit's own Java library
java -cp /o/t Patch out/lsd.jar /o/c
jar cf0M build/smartphone.jar -C /o/c .
jar tf build/smartphone.jar
javap -v -cp /o/c smartphone.Entry | grep major

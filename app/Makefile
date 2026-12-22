.PHONY: Device-Release clean

Device-Release:
	mkdir -p arm/o.le-v7/.obj arm/o.le-v7/.moc arm/o.le-v7/.rcc arm/o.le-v7/.ui
	cd arm && qmake ../SableWatch.pro -spec blackberry-armv7le-qcc CONFIG+=release
	sed -i 's|/\.obj|o.le-v7/.obj|g; s|/\.moc|o.le-v7/.moc|g; s|/\.rcc|o.le-v7/.rcc|g; s|/\.ui|o.le-v7/.ui|g; s| /SableWatch\.so| o.le-v7/SableWatch.so|g' arm/Makefile
	cd arm && $(MAKE)
	# Service: its own build directory. The sed only touches paths that qmake left empty ("/.obj").
	mkdir -p arm-service/o.le-v7/.obj arm-service/o.le-v7/.moc
	cd arm-service && qmake ../SableService.pro -spec blackberry-armv7le-qcc CONFIG+=release
	sed -i -e 's@\(^\|[[:space:]=]\|-I\)/\.\(obj\|moc\|rcc\|ui\)@\1o.le-v7/.\2@g' -e 's@\(^\|[[:space:]=]\)/SableWatchService\([[:space:]:]\|$$\)@\1o.le-v7/SableWatchService\2@g' arm-service/Makefile
	cd arm-service && $(MAKE)
	bin=$$(find arm-service -type f -name SableWatchService | head -n 1); test -n "$$bin" && cp "$$bin" arm/o.le-v7/SableWatchService

clean:
	rm -rf arm arm-service

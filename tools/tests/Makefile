ROOT := ../..
CXXFLAGS := -std=gnu++17 -Wall -Wextra -Werror -I$(ROOT)/src

test: versionCompare_test dtc_test tempAlert_test adapterPick_test ecuScan_test wifiKeep_test
	./versionCompare_test
	./dtc_test
	./tempAlert_test
	./adapterPick_test
	./ecuScan_test
	./wifiKeep_test

versionCompare_test: versionCompare_test.cpp $(ROOT)/src/versionCompare.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^

dtc_test: dtc_test.cpp $(ROOT)/src/dtc.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^

tempAlert_test: tempAlert_test.cpp $(ROOT)/src/tempAlert.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^

adapterPick_test: adapterPick_test.cpp $(ROOT)/src/adapterPick.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^

ecuScan_test: ecuScan_test.cpp $(ROOT)/src/ecuScan.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^

wifiKeep_test: wifiKeep_test.cpp $(ROOT)/src/wifiKeep.h
	$(CXX) $(CXXFLAGS) -o $@ $<

clean:
	rm -f versionCompare_test dtc_test tempAlert_test adapterPick_test ecuScan_test wifiKeep_test

.PHONY: test clean

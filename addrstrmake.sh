#!/bin/bash

cd external/pebil/external/ReuseDistance
make
cp libReuseDistance.so ../../lib
cd ../../instcode
make
cd ../../..
# make (to make epax)

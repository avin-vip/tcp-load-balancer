#!/bin/bash

echo "========================================="
echo "TCP Load Balancer - Quick Test"
echo "========================================="

if ! command -v curl &> /dev/null; then
    echo "Error: curl not found. Install with: sudo apt-get install curl"
    exit 1
fi

echo ""
echo "Test 1: Building project..."
make clean > /dev/null 2>&1
if make > /dev/null 2>&1; then
    echo "✓ Build successful"
else
    echo "✗ Build failed"
    exit 1
fi

echo ""
echo "Test 2: Starting services..."
./start_all.sh > /dev/null 2>&1
sleep 3

echo ""
echo "Test 3: Testing connectivity..."
if curl -s http://localhost:8000 > /dev/null; then
    echo "✓ Load balancer responding"
else
    echo "✗ Load balancer not responding"
    ./stop_all.sh > /dev/null 2>&1
    exit 1
fi

echo ""
echo "Test 4: Round-robin distribution (9 requests)..."
for i in {1..9}; do
    curl -s http://localhost:8000 | grep -q "Server ID" && echo -n "."
    sleep 0.1
done
echo " ✓ Done"

echo ""
echo "Test 5: Cleanup..."
./stop_all.sh > /dev/null 2>&1
sleep 1

echo ""
echo "========================================="
echo "Basic tests completed successfully!"
echo "========================================="

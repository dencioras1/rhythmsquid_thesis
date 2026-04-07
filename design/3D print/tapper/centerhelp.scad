$fn=40;

cylinder(d=24,h=2);
difference(){
    cylinder(d=19,h=40);
    translate([0,0,38])cylinder(d=15,h=5);
}
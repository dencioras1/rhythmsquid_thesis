$fn=40;
ridge();
module clamp(){
difference(){
cube([20,11,3]);
    translate([4,7,0])cylinder(d=3,h=10);
    translate([16,7,0])cylinder(d=3,h=10);
      translate([4,7,1.5])cylinder(d1=3,d2=5,h=1.55);
    translate([16,7,1.5])cylinder(d1=3,d2=5,h=1.55);  
}
cube([20,3,21]);

translate([0,-8,18])cube([20,11,3]);
}

module ridge(){
    difference(){
cube([20,11,3]);
    translate([4,7,0])cylinder(d=3,h=10);
    translate([16,7,0])cylinder(d=3,h=10);
      translate([4,7,1.5])cylinder(d1=3,d2=5,h=1.55);
    translate([16,7,1.5])cylinder(d1=3,d2=5,h=1.55);  
}
cube([20,3,11]);
}
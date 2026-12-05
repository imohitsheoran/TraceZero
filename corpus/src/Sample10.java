public class Sample10 {
    private final int value = 10;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample10().add(1));
    }
}
